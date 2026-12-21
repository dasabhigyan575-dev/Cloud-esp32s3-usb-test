// ESP32-S3: check a USB pen drive for /test.txt once per second.
//   file found  -> GREEN (solid)
//   no file     -> RED (blinking)
//   no drive    -> BLUE (solid)
#include <stdio.h>
#include <sys/stat.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "usb/usb_host.h"
#include "usb/msc_host.h"
#include "usb/msc_host_vfs.h"
#include "led_strip.h"

// Onboard RGB LED: GPIO48 on DevKitC-1 v1.0, GPIO38 on v1.1. Change if needed.
#define LED_GPIO   48
#define MOUNT_PATH "/usb"
#define BRIGHT     32   // 0-255, keep low, these LEDs are bright

static const char *TAG = "usbtest";
static led_strip_handle_t strip;
static volatile bool drive_present = false;
static volatile uint8_t drive_addr = 0;

static void led(uint8_t r, uint8_t g, uint8_t b)
{
    led_strip_set_pixel(strip, 0, r, g, b);
    led_strip_refresh(strip);
}

static void usb_host_task(void *arg)
{
    while (1) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
        if (flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) {
            usb_host_device_free_all();
        }
    }
}

static void msc_event_cb(const msc_host_event_t *event, void *arg)
{
    if (event->event == MSC_DEVICE_CONNECTED) {
        drive_addr = event->device.address;
        drive_present = true;
        ESP_LOGI(TAG, "Drive connected");
    } else if (event->event == MSC_DEVICE_DISCONNECTED) {
        drive_present = false;
        ESP_LOGI(TAG, "Drive removed");
    }
}

// Fresh mount every call -> no stale cache. Returns 1 found, 0 not found, -1 no/failed device.
static int check_drive(void)
{
    if (!drive_present) return -1;

    msc_host_device_handle_t dev;
    if (msc_host_install_device(drive_addr, &dev) != ESP_OK) return -1;

    const esp_vfs_fat_mount_config_t mcfg = {
        .format_if_mount_failed = false,
        .max_files = 2,
        .allocation_unit_size = 8192,
    };
    msc_host_vfs_handle_t vfs;
    int result = -1;
    if (msc_host_vfs_register(dev, MOUNT_PATH, &mcfg, &vfs) == ESP_OK) {
        struct stat st;
        result = (stat(MOUNT_PATH "/test.txt", &st) == 0) ? 1 : 0;
        msc_host_vfs_unregister(vfs);
    }
    msc_host_uninstall_device(dev);
    return result;
}

void app_main(void)
{
    led_strip_config_t scfg = { .strip_gpio_num = LED_GPIO, .max_leds = 1 };
    led_strip_rmt_config_t rcfg = { .resolution_hz = 10 * 1000 * 1000 };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&scfg, &rcfg, &strip));
    led(0, 0, BRIGHT);

    const usb_host_config_t host_cfg = { .intr_flags = ESP_INTR_FLAG_LEVEL1 };
    ESP_ERROR_CHECK(usb_host_install(&host_cfg));
    xTaskCreate(usb_host_task, "usb_host", 4096, NULL, 2, NULL);

    const msc_host_driver_config_t msc_cfg = {
        .create_backround_task = true,
        .task_priority = 5,
        .stack_size = 4096,
        .callback = msc_event_cb,
    };
    ESP_ERROR_CHECK(msc_host_install(&msc_cfg));

    while (1) {
        int r = check_drive();
        if (r == 1) {
            ESP_LOGI(TAG, "test.txt found");
            led(0, BRIGHT, 0);
            vTaskDelay(pdMS_TO_TICKS(1000));
        } else if (r == 0) {
            ESP_LOGI(TAG, "test.txt NOT found");
            led(BRIGHT, 0, 0);
            vTaskDelay(pdMS_TO_TICKS(500));
            led(0, 0, 0);
            vTaskDelay(pdMS_TO_TICKS(500));
        } else {
            ESP_LOGI(TAG, "No drive");
            led(0, 0, BRIGHT);
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}

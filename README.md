# Cloud-esp32s3-usb-test
This helps to test the USB port of an esp32s3, by testing it with a pen drive with a specific file in it. The file is named text.txt. It reads that file, and if it can find the file, it puts it's RGB light to Green. If not, it flashes red. If it cannot find a device, blue. It refreshes itself every 1 sec. And it is built on the ESP-IDF toolchain.

ESP32 GATT Debug Tool

This is an ESP-IDF project aiming to mimic a generic airtag style device for debugging. 
It builds a firmware that expose the necessary GATT services and characteristics using the ESP's NimBLE library, 
then logs connection data (GAP events & GATT accesses) to serial.

How to build:

 - Install ESP-IDF
 - From the project root directory, run:
       idf.py build

 - To flash the firmware to the device:
       idf.py flash

 - To view serial output from the device (HINT: CTRL + T + X to close the monitor):
       idf.py monitor

 - To clean build directory:
       idf.py fullclean



# Storage
Two volumes: the microSD card (shared SPI bus, CS 13) and LittleFS in the `spiffs` partition. Everything NOU writes lives under `/NOU`. The file manager browses, views, copies, moves, renames and deletes; downloads and captures go to the SD card, or to flash when no card is present (Settings > Power & Startup > Save files to).

# CYD Diagnostics v0.1.3

Standalone board check for the classic 4 MB ESP32-2432S028 dual USB with resistive XPT2046 touch. This targets the common wiring below. Other CYDs and S3 boards may differ. No credentials, cloud connection or SD card required.

## Build and install

Push these files including .github/workflows to GitHub. Choose Actions → CYD factory image → successful run → Artifacts → CYD-Diagnostics-v0.1.3-FlashDock. Extract the downloaded ZIP. Only the generated factory .bin is meant for FlashDock. The source ZIP is not flashable.

Back up any existing firmware/settings you need. Remove the microSD for the first flash. Use a data cable, close serial monitors, open FlashDock over trusted HTTPS, choose Local file and ESP32, select the factory .bin, paste just the 64 hex characters from SHA256SUMS.txt and prepare. Verify the checksum matches and confirm the offset-zero image. Connect, choose the board's COM port and install. Keep power connected. This replaces the running firmware and partition table and can destroy stored data. The merged file includes the ESP32 bootloader at 0x1000, partitions at 0x8000, boot_app0 at 0xe000 and firmware at 0x10000. Never flash the bare PlatformIO firmware.bin at zero.

Optional catalog integration: copy the generated binary to FlashDock's site/firmware directory and append the generated catalog.json entry to the existing JSON array. Replace the file only if the library is empty.

Local alternative with Python 3.11 and the standard PlatformIO home:

    python -m pip install platformio==6.1.18
    pio run -e dual
    python package_image.py

Output is in dist/. The packager assumes the default esp32dev Arduino partition layout. Run python -m unittest to test packaging logic with synthetic data.

## Controls

Tap BOOT after startup to advance. RST returns to Board. Do not hold BOOT while powering on or pressing RST unless entering the ROM downloader. Use the FlashDock serial monitor at 115200 and press RST to capture startup. Disconnect the installer before opening the monitor.

1. Board shows flash, PSRAM, current free heap, minimum heap and largest allocatable block. These describe this firmware only.
2. Display should show red, green, blue, white, black from left to right. The speed is full-screen solid fills per second, not game FPS. If blank or inverted, reset, wait five seconds, then hold BOOT for two seconds and release. Each long press on pages 1–4 cycles ST7789 normal (new default), ILI9341 inverted, ILI9341 normal, ST7789 inverted. Selection persists in NVS. Record the working profile.
3. Touch asks for three target taps. Lift fully for half a second between taps. Trace a line to check mapping. Calibration is temporary and raw points are logged on serial. Tap BOOT to skip a failed test.
4. RGB cycles the rear LED. Compare against the expected color.
5. Storage shows mount and reported capacity. Power off before inserting/removing a card. Back up the card first. FAT16/32 and exFAT are supported by SdFat. No autoformat. Hold BOOT for two seconds and release for a read-only rescan. Holding BOOT for four seconds or longer on a mounted card attempts a 16 KiB write/read comparison, then deletes its own CYDTEST.TMP. Existing files with that name block the test. Timings go to serial. Do not remove power during the test. This is not a full-capacity check. For a blank display reset before changing profile.
6. Wi-Fi runs a 2.4 GHz scan and reports count and strongest signal, without listing SSIDs or testing login or internet connectivity. Wait a few seconds for the scan and one automatic retry on failure or zero results. Hold BOOT for two seconds and release to rescan, or tap to return to Board. On failure note the step and code. The serial monitor logs both attempts. No SSIDs or addresses are logged.

## Wiring assumptions (GPIO)

LCD HSPI SCK 14, MISO 12, MOSI 13, CS 15, DC 2, backlight 21. Touch software SPI CLK 25, input to controller 32, output 39, CS 33. SD VSPI SCK 18, MISO 19, MOSI 23, CS 5. Active-low RGB 4/16/17. BOOT 0.

Initial bring-up build. Physical hardware validation pending.

## Storage diagnosis
The probe tries SPI limits of 10, 4 and 1 MHz until a mount succeeds. On failure the display retains the furthest step reached, with slower speeds breaking ties. FlashDock Serial monitor at 115200 shows each attempt when you rescan.

- Init means card initialization failed. A missing card, poor contact or an SPI problem can look identical.
- Capacity means initialization succeeded but the sector count was unavailable.
- Read LBA0 means the first sector could not be read.
- Filesystem means sector zero was readable but SdFat could not mount the volume. A 00 / 00 code can occur without a transport error.
- FAT or exFAT means a volume mounted. Layout hints are signature checks only. GPT marker means a protective MBR entry. MBR late means a later entry appears usable. SDHC vs SDXC is inferred from reported sector count.
- Reported GB and the optional small test do not establish genuine card capacity. No card formatting is performed.

## v0.1.3
For SdFat 2.2.3 a null factory result can hide the SD command that failed.
The probe now owns the SPI card driver directly and captures its code/data
before cleanup. CMD0, CMD8, ACMD41 and CMD58 name the stage, not the root cause.
Leave the card formatted as-is. Power off, seat it, boot and open Storage.
Report Result and Err/data. For every attempt, open Serial monitor at 115200
and hold BOOT on Storage for two seconds, then release before four seconds.

# Add your board

You have another board, and want this firmware on it? Find out how it is wired, and
[open an issue with your findings][issue]. Then it can be supported in this repository.

You don't have to be an expert. For [IN-16x6 v1.0](in-16x6-v1.0/index.md), Claude read the pins and timings from the original firmware, and
they were right at the first start. This page shows how to repeat that with [Claude Code](https://claude.com/claude-code) or another coding agent.

!!! danger "The tubes run on about 170 V"
    Unplug the clock and let the capacitors discharge before you touch the board. Take the tubes out before you connect USB, unplug the
    normal supply, and don't touch the board while it has power. You do this at your own risk.

!!! warning "Only read, don't write"
    Nothing on this page changes the clock. Don't let an agent flash anything, and don't try pins by guessing.

## 1. Take photos

Front and back of the board, sharp and with light from the side, so that the print on the chips is readable. Write down:

- the name, revision and date printed on the board
- the controller (the print on the metal cover or the small board) and the other chips
- the version of the original firmware, from the web interface of the clock

## 2. Save the original firmware

You need [esptool](https://github.com/espressif/esptool) and a connection to the controller: USB, or a 3.3 V serial adapter if the board has no
USB port for data.

```shell
git clone https://github.com/markusressel/esphome-pulsar-nixie
cd esphome-pulsar-nixie
mkdir backups/my-board
esptool flash-id                                             # which chip it is, and how large its flash
esptool read-flash 0 ALL backups/my-board/flash.bin          # only reads
esptool read-flash 0 ALL backups/my-board/verify.bin         # once more
cmp backups/my-board/flash.bin backups/my-board/verify.bin   # no output: both are the same
```

Git ignores everything in `backups/`. With an ESP32-C3, `just backup` does all of this.

!!! warning "Never publish this file"
    It contains your Wi-Fi password and the closed firmware of the maker. Don't attach it to an issue. Keep a copy: it is your only way back.

## 3. Let an agent analyse it

Start the agent in the folder of the repository, give it your photos, and paste this:

```text
I have a PulsarNixieClock with a board that this repository doesn't support yet. Find out how it is wired, so that support can be added.

Read AGENTS.md first, then docs/hardware/in-16x6-v1.0/index.md and docs/hardware/in-16x6-v1.0/original-firmware.md: they are the example of
what the result should look like.

Input: my photos of the board, and the flash of the original firmware in backups/my-board/flash.bin.

Rules:
- Only read. Never flash, erase or write to the clock, and don't connect to it.
- Read the partition table at 0x8000 and extract only the app partition that is in use. Don't read or print the contents of the nvs partition
  or any Wi-Fi name or password.
- Keep all extracted files and disassemblies in backups/my-board/, which git ignores. Don't upload them anywhere.
- tools/disassemble.py only handles the ESP32-C3 (RISC-V). An ESP32 or ESP32-S3 needs a disassembler for Xtensa.

Find out, each with the address in the firmware or the part in the photo that proves it:
1. The chip, its flash size, and the version of the original firmware.
2. Every GPIO that is set up: its direction, its level at rest, and what it does.
3. How a digit gets to a tube: shift registers (order of the bits, which edge, latch) or direct pins and a decoder like the K155ID1
   (which pin is which bit, and how the digits map), and which tube is number 0.
4. The multiplexing: how long each tube is lit, and whether there is a pause between two tubes.
5. The dots, the LEDs (type, number, color order), the buzzer (active high or low, frequency), buttons.
6. The I2C pins and the addresses of the clock chip and the climate sensor.
7. Whether a pin switches the high voltage, and which pins must never float or be high at the start.

Mark every statement as "proven", "likely" or "unknown". Don't guess: a wrong pin can destroy the tubes. Then check your own result a second
time, independently, starting from the firmware again.

Write the result to backups/my-board/findings.md in the form of the two example pages, without any personal data and without code of the
original firmware.
```

The agent sends parts of what it reads to its provider. The rules above keep your Wi-Fi password out of it, but check what it does.

## 4. Open an issue

[Open an issue with the template "Another board"][issue], and paste the findings and the photos. Before you send it, make sure that it contains no
Wi-Fi name, password, address or serial number.

Findings that are incomplete help too. So does an issue with only the photos.

## What happens then

The board gets its own configuration and its own page here. Somebody with that board has to test it: that will probably be you, step by step,
first without the tubes.

[issue]: https://github.com/markusressel/esphome-pulsar-nixie/issues/new?template=another-board.yml

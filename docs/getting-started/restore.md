# Back to the original

`just restore` writes the first backup made by `just backup` back over USB: the original firmware with its settings.

1. Unplug the clock, let the capacitors discharge, and take the tubes out, as for the [installation](install.md#flash-over-usb).
2. Connect only USB and run `just restore`, with the port if it isn't `/dev/ttyACM0`. It checks the backup and asks before it writes.
3. Unplug USB, wait for the capacitors, insert the tubes, and connect the normal supply.

!!! danger "Without a backup there is no way back"
    The maker's firmware isn't part of this project.

The recipe `just restore-1-2-0` needs an older image that only the author has.

# Backups

Flash images of the original firmware, one folder per backup, written by `just backup`:

- `flash.bin`: the whole flash. Contains the Wi-Fi password and the maker's closed firmware, so git ignores it.
- `flash.bin.sha256`, `security-info.txt`

**Keep a second copy outside this folder**: git doesn't have one.

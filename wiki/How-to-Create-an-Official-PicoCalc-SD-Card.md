# How to Create an Official PicoCalc SD Card  

Use this procedure only to prepare a **blank** card with ClockworkPi's
original layout. A [BIOS update with F4](https://github.com/RDeckard/PicoCalc/blob/master/Code/picocalc_recovery/README.md)
uses the existing FAT32 card. Repartitioning it destroys saved programs,
OS backups and any BIOS recovery files.

⚠ Warning: This process involves disk partitioning and formatting, which may result in data loss if performed incorrectly. Do not proceed unless you have sufficient experience with Linux system administration.

We are not responsible for any data loss or damage caused by improper use of these instructions. Proceed at your own risk.


## Script  

```bash
#!/bin/bash

set -eu
if [[ $# != 1 || ! "$1" =~ ^sd[a-z]+$ ]]; then
  echo "Expected a USB card reader device name such as sdb"
  exit 1
fi
DEVICE="/dev/$1"
if [[ ! -b "$DEVICE" || "$(lsblk -dnro TYPE "$DEVICE")" != disk ]]; then
  echo "Cannot identify a whole disk at $DEVICE"
  exit 1
fi


lsblk -o NAME,MODEL,SIZE,TYPE,MOUNTPOINTS "$DEVICE"
mounts=$(lsblk -nro MOUNTPOINTS "$DEVICE")
if [[ -n "${mounts//[[:space:]]/}" ]]; then
  echo "Unmount all partitions on this card first."
  exit 1
fi

echo "All data on $DEVICE will be erased."
read -r -p "Erase this disk? (y/n) " confirm
if [ "$confirm" != "y" ]; then
  echo "Canceled"
  exit 1
fi


echo "Begin partition..."

# use parted to create msdos partition table
echo "Create msdos partition table..."
parted "$DEVICE" mklabel msdos


TOTAL_SIZE=$(lsblk -bdno SIZE "$DEVICE")
SIZE_MB=$(( TOTAL_SIZE / 1024 / 1024 ))


PART1_SIZE=$(( SIZE_MB - 32 ))


echo "Create first partition in size ${PART1_SIZE}MB, FAT32..."
parted "$DEVICE" mkpart primary fat32 1MiB ${PART1_SIZE}MiB


sleep 2

echo "Format first partition FAT32..."
mkfs.fat -F32 -v "${DEVICE}1"


echo "Create second partition in size 32MB..."
parted "$DEVICE" mkpart primary ${PART1_SIZE}MiB 100%


echo "All done："
fdisk -l "$DEVICE"
```

## How to Use the Script

Save the script as `partition_usb_32mb.sh`. It assumes a USB card reader
with a disk name such as `sdb` and partitions named `sdb1` and `sdb2`.
Use `lsblk -o NAME,MODEL,SIZE,TYPE,MOUNTPOINTS` before and after inserting
the blank card. Verify its identity and unmount its partitions. Replace
`CARD_DEVICE` below with the verified disk name, without `/dev/`.

```bash
sudo bash partition_usb_32mb.sh CARD_DEVICE
```

The first partition holds FAT32 files. Copy the contents of the
[original Pico 1 SD directory](https://github.com/clockworkpi/PicoCalc/tree/master/Bin/PicoCalc%20SD)
to its root if you want ClockworkPi's setup.

## Optional FUZIX filesystem

FUZIX uses the second, 32 MiB partition. Obtain a matching `filesystem.img`
from your FUZIX build. A UF2 is the Pico application, not a filesystem
image. Verify the partition size, device name and unmounted state again.
Replace `SECOND_PARTITION` with that partition's name. This command
overwrites data on the selected partition.

```bash
sudo dd if=filesystem.img of=/dev/SECOND_PARTITION conv=nocreat,fsync
```

## Example Partition Layout

After running the script, your SD card should have the following partition structure:

```
Disk /dev/sdb: 59.48 GiB, 63864569856 bytes, 124735488 sectors
Disk model: STORAGE DEVICE  
Units: sectors of 1 * 512 = 512 bytes
Sector size (logical/physical): 512 bytes / 512 bytes
I/O size (minimum/optimal): 512 bytes / 512 bytes
Disklabel type: dos
Disk identifier: 0x66a93eb2

Device     Boot     Start       End   Sectors  Size Id Type
/dev/sdb1            2048 124669951 124667904 59.4G  c W95 FAT32 (LBA)
/dev/sdb2       124669952 124735487     65536   32M 83 Linux
```

Eject the card safely before using it in the PicoCalc.


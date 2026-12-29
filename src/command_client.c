#define _DEFAULT_SOURCE

#include "command_client.h"
#include "protocol.h"
#include "config.h"
#include "helper.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <stdint.h>
#include <unistd.h>
#include <libudev.h>


int command_list_dir(int fd, const char *path) {
    DIR *dir;
    struct dirent *entry;

    dir = opendir(path);
    if (dir == NULL) { send_u32(fd, 1); return -1; }

    if (send_u32(fd, 0) == -1) { closedir(dir); return -1; }

    /* Single pass: stream each entry, then an ENTRY_END sentinel.
       Avoids the count-then-reopen race where the directory changes
       between the two passes and desynchronises the protocol. */
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) continue;

        uint32_t type = (entry->d_type == DT_DIR) ? ENTRY_DIR : ENTRY_FILE;
        if (send_u32(fd, type) == -1) { closedir(dir); return -1; }
        if (send_string(fd, entry->d_name) == -1) { closedir(dir); return -1; }
    }
    closedir(dir);

    if (send_u32(fd, ENTRY_END) == -1) return -1;
    return 0;
}

int command_get_file(int fd, const char *path) {
    FILE *file;
    uint8_t buffer[FILE_BUFFER_SIZE];
    long file_size;
    size_t bytes_read;

    file = fopen(path, "rb");
    if (file == NULL) { send_u32(fd, 1); return -1; }

    /* Determine size before committing to a "success" status, and check
       every step: ftell() can return -1, and the 32-bit wire field cannot
       represent sizes above UINT32_MAX. Report failure (status 1) if so. */
    if (fseek(file, 0, SEEK_END) != 0) { send_u32(fd, 1); fclose(file); return -1; }
    file_size = ftell(file);
    if (file_size < 0 || (unsigned long)file_size > UINT32_MAX) {
        send_u32(fd, 1); fclose(file); return -1;
    }
    rewind(file);

    if (send_u32(fd, 0) == -1) { fclose(file); return -1; }
    if (send_u32(fd, (uint32_t)file_size) == -1) { fclose(file); return -1; }

    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        if (send_u32(fd, (uint32_t)bytes_read) == -1) { fclose(file); return -1; }
        if (send_all(fd, buffer, bytes_read) == -1) { fclose(file); return -1; }
    }

    if (send_u32(fd, 0) == -1) { fclose(file); return -1; }
    fclose(file);
    return 0;
}

int command_put_file(int fd, const char *path) {
    FILE *file;
    uint8_t buffer[FILE_BUFFER_SIZE];
    uint32_t chunk_size;

    file = fopen(path, "wb");
    if (file == NULL) { send_u32(fd, 1); return -1; }
    if (send_u32(fd, 0) == -1) { fclose(file); return -1; }

    while (1) {
        if (recv_u32(fd, &chunk_size) == -1) { fclose(file); return -1; }
        if (chunk_size == 0) break;
        if (chunk_size > FILE_BUFFER_SIZE) { fclose(file); return -1; }
        if (recv_all(fd, buffer, chunk_size) == -1) { fclose(file); return -1; }
        if (fwrite(buffer, 1, chunk_size, file) != chunk_size) { fclose(file); return -1; }
    }
    fclose(file);
    return 0;
}

int command_delete(int fd, const char *path) {
    struct stat st;
    if (stat(path, &st) == -1) { send_u32(fd, 1); return -1; }
    if (!S_ISREG(st.st_mode)) { send_u32(fd, 1); return -1; }
    if (remove(path) == -1) { send_u32(fd, 1); return -1; }
    send_u32(fd, 0);
    return 0;
}

/* ═══════════════════════════════════════════════════════════════
   NOUVELLE COMMANDE : LIST DEVICES (udev)
   ═══════════════════════════════════════════════════════════════ */

static const char *disk_subtype(struct udev_device *dev) {
    if (udev_device_get_property_value(dev, "ID_CDROM"))
        return "CD/DVD";
    const char *bus = udev_device_get_property_value(dev, "ID_BUS");
    if (bus && strcmp(bus, "usb") == 0) return "USB (amovible)";
    const char *nm = udev_device_get_sysname(dev);
    if (nm && strncmp(nm, "nvme", 4) == 0) return "SSD NVMe";
    if (nm && strncmp(nm, "loop", 4) == 0) return "Loop (virtuel)";
    if (nm && strncmp(nm, "dm-",  3) == 0) return "LVM/LUKS";
    const char *rpm = udev_device_get_property_value(dev, "ID_ATA_ROTATION_RATE_RPM");
    if (rpm && strcmp(rpm, "0") == 0) return "SSD interne";
    return "Disque interne";
}

int command_list_devices(int fd) {
    struct udev *udev = NULL;
    struct udev_enumerate *enumerate = NULL;
    struct udev_list_entry *devices = NULL;
    struct udev_list_entry *entry = NULL;

    udev = udev_new();
    if (!udev) { send_u32(fd, 1); return -1; }

    enumerate = udev_enumerate_new(udev);
    if (!enumerate) {
        udev_unref(udev);
        send_u32(fd, 1);
        return -1;
    }

    udev_enumerate_add_match_subsystem(enumerate, "block");
    udev_enumerate_add_match_subsystem(enumerate, "usb");
    udev_enumerate_add_match_subsystem(enumerate, "net");
    udev_enumerate_add_match_subsystem(enumerate, "input");
    udev_enumerate_add_match_subsystem(enumerate, "pci");
    udev_enumerate_add_match_subsystem(enumerate, "tty");

    udev_enumerate_scan_devices(enumerate);

    devices = udev_enumerate_get_list_entry(enumerate);
    if (!devices) {
        udev_enumerate_unref(enumerate);
        udev_unref(udev);
        send_u32(fd, 1);
        return -1;
    }

    send_u32(fd, 0);

    udev_list_entry_foreach(entry, devices) {
        const char *syspath = udev_list_entry_get_name(entry);
        struct udev_device *dev = udev_device_new_from_syspath(udev, syspath);
        if (!dev) continue;

        const char *subsystem = udev_device_get_subsystem(dev);
        const char *devtype   = udev_device_get_devtype(dev);
        const char *devnode   = udev_device_get_devnode(dev);
        const char *name      = udev_device_get_sysname(dev);

        int keep = 0;

        if (subsystem && strcmp(subsystem, "usb") == 0) {
            if (devtype && strcmp(devtype, "usb_device") == 0) keep = 1;
        }
        else if (subsystem && strcmp(subsystem, "block") == 0) {
            if (devtype && (strcmp(devtype, "disk") == 0 ||
                            strcmp(devtype, "partition") == 0)) keep = 1;
        }
        else if (subsystem && strcmp(subsystem, "net") == 0) {
            keep = 1;
        }
        else if (subsystem && strcmp(subsystem, "input") == 0) {
            if (devnode) keep = 1;
        }
        else if (subsystem && strcmp(subsystem, "pci") == 0) {
            if (devnode) keep = 1;
        }
        else if (subsystem && strcmp(subsystem, "tty") == 0) {
            if (devnode) keep = 1;
        }

        if (keep == 1) {
            if (subsystem && strcmp(subsystem, "block") == 0) {
                int is_partition = (devtype && strcmp(devtype, "partition") == 0);

                if (is_partition) {
                    const char *parent_name = "";
                    struct udev_device *parent =
                        udev_device_get_parent_with_subsystem_devtype(dev, "block", "disk");
                    if (parent) {
                        const char *pn = udev_device_get_sysname(parent);
                        if (pn) parent_name = pn;
                    }
                    const char *size = udev_device_get_sysattr_value(dev, "size");
                    const char *bus  = udev_device_get_property_value(dev, "ID_BUS");

                    send_u32(fd, CAT_DISK);
                    send_string(fd, name ? name : "");
                    send_string(fd, "partition");
                    send_string(fd, parent_name);
                    send_string(fd, "");
                    send_string(fd, "");
                    send_string(fd, "");
                    send_string(fd, size ? size : "");
                    send_string(fd, bus  ? bus  : "");
                    send_string(fd, "");
                    send_string(fd, "");
                } else {
                    const char *model     = udev_device_get_sysattr_value(dev, "model");
                    const char *vendor    = udev_device_get_sysattr_value(dev, "vendor");
                    const char *serial    = udev_device_get_sysattr_value(dev, "serial");
                    const char *size      = udev_device_get_sysattr_value(dev, "size");
                    const char *removable = udev_device_get_sysattr_value(dev, "removable");
                    const char *bus       = udev_device_get_property_value(dev, "ID_BUS");

                    send_u32(fd, CAT_DISK);
                    send_string(fd, name ? name : "");
                    send_string(fd, "disk");
                    send_string(fd, "");
                    send_string(fd, model     ? model     : "");
                    send_string(fd, vendor    ? vendor    : "");
                    send_string(fd, serial    ? serial    : "");
                    send_string(fd, size      ? size      : "");
                    send_string(fd, bus       ? bus       : "");
                    send_string(fd, removable ? removable : "");
                    send_string(fd, disk_subtype(dev));
                }
            }
            else if (subsystem && strcmp(subsystem, "usb") == 0) {
                const char *vendor = udev_device_get_property_value(dev, "ID_VENDOR");
                const char *model  = udev_device_get_property_value(dev, "ID_MODEL");
                const char *vid    = udev_device_get_sysattr_value(dev, "idVendor");
                const char *pid    = udev_device_get_sysattr_value(dev, "idProduct");
                const char *serial = udev_device_get_sysattr_value(dev, "serial");
                const char *speed  = udev_device_get_sysattr_value(dev, "speed");

                send_u32(fd, CAT_USB);
                send_string(fd, name   ? name   : "");
                send_string(fd, vendor ? vendor : "");
                send_string(fd, model  ? model  : "");
                send_string(fd, vid    ? vid    : "");
                send_string(fd, pid    ? pid    : "");
                send_string(fd, serial ? serial : "");
                send_string(fd, speed  ? speed  : "");
            }
            else if (subsystem && strcmp(subsystem, "net") == 0) {
                const char *mac   = udev_device_get_sysattr_value(dev, "address");
                const char *state = udev_device_get_sysattr_value(dev, "operstate");
                const char *speed = udev_device_get_sysattr_value(dev, "speed");
                const char *mtu   = udev_device_get_sysattr_value(dev, "mtu");
                const char *bus   = udev_device_get_property_value(dev, "ID_BUS");

                send_u32(fd, CAT_NET);
                send_string(fd, name  ? name  : "");
                send_string(fd, mac   ? mac   : "");
                send_string(fd, state ? state : "");
                send_string(fd, speed ? speed : "");
                send_string(fd, mtu   ? mtu   : "");
                send_string(fd, bus   ? bus   : "");
            }
            else if (subsystem && strcmp(subsystem, "input") == 0) {
                const char *iname = udev_device_get_property_value(dev, "NAME");
                const char *type  = "other";
                if (udev_device_get_property_value(dev, "ID_INPUT_MOUSE"))         type = "mouse";
                else if (udev_device_get_property_value(dev, "ID_INPUT_KEYBOARD")) type = "keyboard";
                else if (udev_device_get_property_value(dev, "ID_INPUT_TOUCHPAD")) type = "touchpad";

                send_u32(fd, CAT_INPUT);
                send_string(fd, iname ? iname : (name ? name : ""));
                send_string(fd, type);
                send_string(fd, devnode ? devnode : "");
            }
            else {
                send_u32(fd, CAT_OTHER);
                send_string(fd, subsystem ? subsystem : "");
                send_string(fd, name      ? name      : "");
                send_string(fd, devtype   ? devtype   : "");
                send_string(fd, devnode   ? devnode   : "");
            }
        }

        udev_device_unref(dev);
    }

    send_u32(fd, CAT_END);

    udev_enumerate_unref(enumerate);
    udev_unref(udev);
    return 0;
}

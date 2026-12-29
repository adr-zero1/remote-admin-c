#define _DEFAULT_SOURCE

#include "command_server.h"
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




int command_list_dir_receive(int fd)
{
    uint32_t status;
    uint32_t type;
    uint32_t count = 0;

    if (recv_u32(fd, &status) == -1)
        return -1;

    if (status != 0) {
        printf("LIST_DIR failed\n");
        return -1;
    }

    /* Read entries until the ENTRY_END sentinel. */
    while (1) {

        char name[NAME_SIZE];

        if (recv_u32(fd, &type) == -1)
            return -1;

        if (type == ENTRY_END)
            break;

        if (recv_string(fd, name, sizeof(name)) == -1)
            return -1;

        if (type == ENTRY_DIR)
            printf("[DIR]  %s\n", name);
        else if (type == ENTRY_FILE)
            printf("[FILE] %s\n", name);

        count++;
    }

    printf("Number of entries: %u\n", count);

    return 0;
}




int command_delete_receive(int fd) {
    uint32_t status;

    if (recv_u32(fd, &status) == -1)
        return -1;

    if (status != 0) {
        printf("DELETE failed\n");
        return -1;
    }

    printf("DELETE successful\n");

    return 0;
}



int command_get_file_receive(int fd, const char *output_path) {
    uint32_t status;
    uint32_t chunk_size;
    uint32_t file_size;
    uint8_t buffer[FILE_BUFFER_SIZE];
    uint32_t received = 0;

    if (recv_u32(fd, &status) == -1)
        return -1;

    if (status != 0) {
        printf("GET_FILE failed on client\n");
        return -1;
    }

    if (recv_u32(fd, &file_size) == -1) {
        return -1 ;
    }

    printf("Receiving file (%u bytes)...\n", file_size);

    FILE *file = fopen(output_path, "wb");

    if (file == NULL) {
        perror("fopen");
        return -1;
    }

    while (1) {

        if (recv_u32(fd, &chunk_size) == -1) {
            fclose(file);
            return -1;
        }

        if (chunk_size == 0) {
            received += chunk_size;
            print_progress(received, file_size);
            break;
        }

        if (chunk_size > FILE_BUFFER_SIZE) {
            fclose(file);
            return -1;
        }

        if (recv_all(fd, buffer, chunk_size) == -1) {
            fclose(file);
            return -1;
        }

        if (fwrite(buffer, 1, chunk_size, file) != chunk_size) {
            fclose(file);
            return -1;
        }

        received += chunk_size;
        print_progress(received, file_size);
    }

    fclose(file);

    return 0;
}

int command_put_file_send(int fd, const char *source_path) {
    uint32_t status;
    FILE *file;
    uint8_t buffer[FILE_BUFFER_SIZE];
    size_t bytes_read;


    if (recv_u32(fd, &status) == -1)
        return -1;

    if (status != 0) {
        printf("Client could not create destination file\n");
        return -1;
    }

    printf("Client is ready to receive file\n");

    file = fopen(source_path, "rb");

    if (file == NULL)
        return -1;

    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {

        if (send_u32(fd, (uint32_t)bytes_read) == -1) {
            fclose(file);
            return -1;
        }

        if (send_all(fd, buffer, bytes_read) == -1) {
            fclose(file);
            return -1;
        }
    }

    if (send_u32(fd, 0) == -1) {
        fclose(file);
        return -1;
    }

    fclose(file);

    return 0;
}

int send_command(int fd, uint32_t command, const char *path)
{
    if (send_u32(fd, command) == -1)
        return -1;

    if (send_string(fd, path) == -1)
        return -1;

    return 0;
}


int command_list_devices_receive(int fd) {
    uint32_t status;
    uint32_t cat;
    int counts[6] = {0};   /* 0=END,1=USB,2=DISK,3=NET,4=INPUT,5=OTHER */

    
    if (recv_u32(fd, &status) == -1) return -1;
    if (status != 0) {
        printf("LIST_DEVICES failed on client\n");
        return -1;
    }

    printf("\n=== Périphériques ===\n");

    while (1) {
        if (recv_u32(fd, &cat) == -1) return -1;
        if (cat == CAT_END) break;

        switch (cat) {

            /* ──────── DISK ──────── */
            case CAT_DISK: {
                char name[64], type[32], parent[64];
                char model[128], vendor[128], serial[128];
                char size[32], bus[32], removable[8], subtype[64];

                recv_string(fd, name,      sizeof(name));
                recv_string(fd, type,      sizeof(type));
                recv_string(fd, parent,    sizeof(parent));
                recv_string(fd, model,     sizeof(model));
                recv_string(fd, vendor,    sizeof(vendor));
                recv_string(fd, serial,    sizeof(serial));
                recv_string(fd, size,      sizeof(size));
                recv_string(fd, bus,       sizeof(bus));
                recv_string(fd, removable, sizeof(removable));
                recv_string(fd, subtype,   sizeof(subtype));

                if (strcmp(type, "partition") == 0) {
                    printf("   |-- [partition] %-10s (parent: %s)\n", name, parent);
                    printf("   |     size : %s\n", size);
                } else {
                    printf("\n[disk] %s\n", name);
                    printf("   %-12s : %s\n", "Model",     model);
                    printf("   %-12s : %s\n", "Vendor",    vendor);
                    printf("   %-12s : %s\n", "Serial",    serial);
                    printf("   %-12s : %s\n", "Size",      size);
                    printf("   %-12s : %s\n", "Bus",       bus);
                    printf("   %-12s : %s\n", "Removable", removable);
                    printf("   %-12s : %s\n", "Type",      subtype);
                }
                counts[CAT_DISK]++;
                break;
            }

            /* ──────── USB ──────── */
            case CAT_USB: {
                char name[64], vendor[128], model[128];
                char vid[16], pid[16], serial[64], speed[16];

                recv_string(fd, name,   sizeof(name));
                recv_string(fd, vendor, sizeof(vendor));
                recv_string(fd, model,  sizeof(model));
                recv_string(fd, vid,    sizeof(vid));
                recv_string(fd, pid,    sizeof(pid));
                recv_string(fd, serial, sizeof(serial));
                recv_string(fd, speed,  sizeof(speed));

                printf("\n[usb] %s\n", name);
                printf("   %-12s : %s\n", "Vendor",     vendor);
                printf("   %-12s : %s\n", "Model",      model);
                printf("   %-12s : %s\n", "Vendor ID",  vid);
                printf("   %-12s : %s\n", "Product ID", pid);
                printf("   %-12s : %s\n", "Serial",     serial);
                printf("   %-12s : %s\n", "Speed",      speed);
                counts[CAT_USB]++;
                break;
            }

            /* ──────── NET ──────── */
            case CAT_NET: {
                char name[64], mac[32], state[16], speed[16], mtu[16], bus[16];

                recv_string(fd, name,  sizeof(name));
                recv_string(fd, mac,   sizeof(mac));
                recv_string(fd, state, sizeof(state));
                recv_string(fd, speed, sizeof(speed));
                recv_string(fd, mtu,   sizeof(mtu));
                recv_string(fd, bus,   sizeof(bus));

                printf("\n[net] %s\n", name);
                printf("   %-12s : %s\n", "MAC",   mac);
                printf("   %-12s : %s\n", "State", state);
                printf("   %-12s : %s\n", "Speed", speed);
                printf("   %-12s : %s\n", "MTU",   mtu);
                printf("   %-12s : %s\n", "Bus",   bus);
                counts[CAT_NET]++;
                break;
            }

            /* ──────── INPUT ──────── */
            case CAT_INPUT: {
                char name[128], type[32], node[64];

                recv_string(fd, name, sizeof(name));
                recv_string(fd, type, sizeof(type));
                recv_string(fd, node, sizeof(node));

                printf("\n[input] %s\n", name);
                printf("   %-12s : %s\n", "Type",    type);
                printf("   %-12s : %s\n", "Devnode", node);
                counts[CAT_INPUT]++;
                break;
            }

            /* ──────── OTHER ──────── */
            case CAT_OTHER: {
                char subsystem[32], name[64], devtype[32], devnode[64];

                recv_string(fd, subsystem, sizeof(subsystem));
                recv_string(fd, name,      sizeof(name));
                recv_string(fd, devtype,   sizeof(devtype));
                recv_string(fd, devnode,   sizeof(devnode));

                printf("\n[%s] %s\n", subsystem, name);
                printf("   %-12s : %s\n", "Devtype", devtype);
                printf("   %-12s : %s\n", "Devnode", devnode);
                counts[CAT_OTHER]++;
                break;
            }

            default:
                printf("[?] Unknown category %u\n", cat);
                return -1;
        }
    }

    printf("\n=== Résumé ===\n");
    printf("USB   : %d\n", counts[CAT_USB]);
    printf("DISK  : %d\n", counts[CAT_DISK]);
    printf("NET   : %d\n", counts[CAT_NET]);
    printf("INPUT : %d\n", counts[CAT_INPUT]);
    printf("OTHER : %d\n", counts[CAT_OTHER]);

    return 0;
}

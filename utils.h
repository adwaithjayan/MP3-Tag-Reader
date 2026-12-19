
#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdint.h>
#include "common.h"

/* Utility constants */
#define COPY_BUFFER_SIZE 4096
#define MAX_SYNCHSAFE_SIZE 0x0FFFFFFF

/* Existing reader utilities */
Status get_file_size(FILE *fp, long *file_size);

uint32_t decode_synchsafe(const unsigned char *bytes);

uint32_t decode_big_endian(const unsigned char *bytes);

/* New editor utilities */
Status copy_bytes(FILE *src, FILE *dest, long size);

Status copy_remaining_data(FILE *src, FILE *dest);

void encode_big_endian(uint32_t size, unsigned char *bytes);

Status encode_synchsafe(uint32_t size, unsigned char *bytes);

Status write_padding(FILE *dest, long padding_size);

#endif /* UTILS_H */

#ifndef ID3_H
#define ID3_H

#include <stdio.h>
#include <stdint.h>
#include "common.h"

/* ID3 header and frame header sizes */
#define ID3_HEADER_SIZE 10
#define FRAME_HEADER_SIZE 10

/* ID3 tag header information */
typedef struct
{
    char identifier[4];
    unsigned char major_version;
    unsigned char revision;
    unsigned char flags;

    uint32_t tag_size;
    long tag_end;

} ID3_Header;

/* ID3 frame header information */
typedef struct
{
    char frame_id[5];
    uint32_t frame_size;

    unsigned char status_flags;
    unsigned char format_flags;

    long frame_start;
    long content_start;
    long frame_end;

} Frame_Header;

/* Function declarations */
Status read_id3_header(FILE *fp, ID3_Header *header,
                       long file_size);

Status read_frame_header(FILE *fp, Frame_Header *frame,
                         long tag_end);

Status validate_padding(FILE *fp, long tag_end);

#endif
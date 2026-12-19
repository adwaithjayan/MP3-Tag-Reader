
#include <stdio.h>
#include <string.h>
#include "id3.h"
#include "utils.h"

Status read_id3_header(FILE *fp, ID3_Header *header,
                       long file_size)
{
    unsigned char raw_header[ID3_HEADER_SIZE];

    if (fseek(fp, 0, SEEK_SET) != 0)
    {
        perror("[ERROR] Unable to locate ID3 header");
        return FAILURE;
    }

    if (fread(raw_header, 1, ID3_HEADER_SIZE, fp) != ID3_HEADER_SIZE)
    {
        fprintf(stderr, "[ERROR] Unable to read ID3 header.\n");
        return FAILURE;
    }

    if (memcmp(raw_header, "ID3", 3) != 0)
    {
        fprintf(stderr, "[ERROR] ID3v2 header not found.\n");
        return FAILURE;
    }

    if (raw_header[3] != 3 || raw_header[4] == 255)
    {
        fprintf(stderr,
                "[ERROR] Unsupported ID3 version: 2.%u.%u\n",
                (unsigned int)raw_header[3],
                (unsigned int)raw_header[4]);

        fprintf(stderr,
                "[INFO] Currently supported: ID3v2.3\n");

        return UNSUPPORTED;
    }

    if (raw_header[5] & 0x1F)
    {
        fprintf(stderr, "[ERROR] Invalid ID3 header flags.\n");
        return FAILURE;
    }

    if (raw_header[5] & 0xC0)
    {
        fprintf(stderr,
                "[ERROR] Unsynchronisation or extended header "
                "is not yet supported.\n");

        return UNSUPPORTED;
    }

    /* Validate synchsafe size bytes */
    for (int i = 6; i < 10; i++)
    {
        if (raw_header[i] & 0x80)
        {
            fprintf(stderr,
                    "[ERROR] Invalid synchsafe tag size.\n");

            return FAILURE;
        }
    }

    memcpy(header->identifier, raw_header, 3);
    header->identifier[3] = '\0';

    header->major_version = raw_header[3];
    header->revision = raw_header[4];
    header->flags = raw_header[5];

    header->tag_size = decode_synchsafe(raw_header + 6);

    header->tag_end =
        (long)header->tag_size + ID3_HEADER_SIZE;

    if (header->tag_end > file_size)
    {
        fprintf(stderr, "[ERROR] Tag size exceeds file size.\n");
        return FAILURE;
    }

    return SUCCESS;
}

/* Validate zero-byte padding */
Status validate_padding(FILE *fp, long tag_end)
{
    long position = ftell(fp);

    if (position < 0)
    {
        perror("[ERROR] Unable to determine padding position");
        return FAILURE;
    }

    if (position > tag_end)
    {
        fprintf(stderr, "[ERROR] Invalid padding boundary.\n");
        return FAILURE;
    }

    while (position < tag_end)
    {
        int ch = getc(fp);

        if (ch == EOF)
        {
            fprintf(stderr, "[ERROR] Unable to read padding.\n");
            return FAILURE;
        }

        if (ch != 0)
        {
            fprintf(stderr, "[ERROR] Invalid tag padding.\n");
            return FAILURE;
        }

        position++;
    }

    return SUCCESS;
}

Status read_frame_header(FILE *fp, Frame_Header *frame,
                         long tag_end)
{
    unsigned char raw_header[FRAME_HEADER_SIZE];

    frame->frame_start = ftell(fp);

    if (frame->frame_start < 0)
    {
        perror("[ERROR] Unable to determine frame position");
        return FAILURE;
    }

    if (frame->frame_start == tag_end)
        return TAG_END;

    if (frame->frame_start > tag_end)
    {
        fprintf(stderr, "[ERROR] Tag boundary exceeded.\n");
        return FAILURE;
    }

    /* Handle padding smaller than a frame header */
    if (tag_end - frame->frame_start < FRAME_HEADER_SIZE)
    {
        if (validate_padding(fp, tag_end) != SUCCESS)
            return FAILURE;

        return TAG_END;
    }

    if (fread(raw_header, 1, FRAME_HEADER_SIZE, fp) != FRAME_HEADER_SIZE)
    {
        fprintf(stderr, "[ERROR] Unable to read frame header.\n");
        return FAILURE;
    }

    /* Detect padding */
    if (raw_header[0] == 0)
    {
        if (fseek(fp, frame->frame_start, SEEK_SET) != 0)
        {
            perror("[ERROR] Unable to locate padding");
            return FAILURE;
        }

        if (validate_padding(fp, tag_end) != SUCCESS)
            return FAILURE;

        return TAG_END;
    }

    memcpy(frame->frame_id, raw_header, 4);
    frame->frame_id[4] = '\0';

    for (int i = 0; i < 4; i++)
    {
        char ch = frame->frame_id[i];

        if (!((ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9')))
        {
            fprintf(stderr, "[ERROR] Invalid frame ID.\n");
            return FAILURE;
        }
    }

    /* Decode frame size */
    frame->frame_size = decode_big_endian(raw_header + 4);

    if (frame->frame_size == 0)
    {
        fprintf(stderr, "[ERROR] Invalid frame size: %s\n",
                frame->frame_id);

        return FAILURE;
    }

    frame->status_flags = raw_header[8];
    frame->format_flags = raw_header[9];

    if ((frame->status_flags & 0x1F) ||
        (frame->format_flags & 0x1F))
    {
        fprintf(stderr, "[ERROR] Invalid flags in frame %s.\n",
                frame->frame_id);

        return FAILURE;
    }

    frame->content_start = ftell(fp);

    if (frame->content_start < 0)
    {
        perror("[ERROR] Unable to determine content position");
        return FAILURE;
    }

    if (frame->content_start > tag_end ||
        frame->frame_size >
            (uint32_t)(tag_end - frame->content_start))
    {
        fprintf(stderr,
                "[ERROR] Frame %s exceeds tag boundary.\n",
                frame->frame_id);

        return FAILURE;
    }

    frame->frame_end =
        frame->content_start + (long)frame->frame_size;

    return SUCCESS;
}

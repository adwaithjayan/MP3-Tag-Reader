
#include "utils.h"

Status get_file_size(FILE *fp, long *file_size)
{
    if (fp == NULL || file_size == NULL)
    {
        fprintf(stderr, "[ERROR] Invalid file size parameters.\n");
        return FAILURE;
    }

    long current_position = ftell(fp);

    if (current_position < 0)
    {
        perror("[ERROR] Unable to determine file position");
        return FAILURE;
    }

    if (fseek(fp, 0, SEEK_END) != 0)
    {
        perror("[ERROR] Unable to seek file");
        return FAILURE;
    }

    long size = ftell(fp);

    if (fseek(fp, current_position, SEEK_SET) != 0)
    {
        perror("[ERROR] Unable to restore file position");
        return FAILURE;
    }

    if (size < 0)
    {
        fprintf(stderr, "[ERROR] Unable to determine file size.\n");
        return FAILURE;
    }

    *file_size = size;

    return SUCCESS;
}

/* Decode a four-byte synchsafe integer */
uint32_t decode_synchsafe(const unsigned char *bytes)
{
    return ((uint32_t)bytes[0] << 21) |
           ((uint32_t)bytes[1] << 14) |
           ((uint32_t)bytes[2] << 7) |
           ((uint32_t)bytes[3]);
}

uint32_t decode_big_endian(const unsigned char *bytes)
{
    return ((uint32_t)bytes[0] << 24) |
           ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8) |
           ((uint32_t)bytes[3]);
}

Status copy_bytes(FILE *src, FILE *dest, long size)
{
    if (src == NULL || dest == NULL ||
        src == dest || size < 0)
    {
        fprintf(stderr, "[ERROR] Invalid copy parameters.\n");
        return FAILURE;
    }

    unsigned char buffer[COPY_BUFFER_SIZE];

    while (size > 0)
    {
        size_t chunk = (size > COPY_BUFFER_SIZE)
                           ? COPY_BUFFER_SIZE
                           : (size_t)size;

        if (fread(buffer, 1, chunk, src) != chunk)
        {
            if (ferror(src))
            {
                perror("[ERROR] Unable to read source file");
            }
            else
            {
                fprintf(stderr,
                        "[ERROR] Unexpected end of source file.\n");
            }

            return FAILURE;
        }

        if (fwrite(buffer, 1, chunk, dest) != chunk)
        {
            perror("[ERROR] Unable to write destination file");
            return FAILURE;
        }

        size -= (long)chunk;
    }

    return SUCCESS;
}

Status copy_remaining_data(FILE *src, FILE *dest)
{
    if (src == NULL || dest == NULL || src == dest)
    {
        fprintf(stderr, "[ERROR] Invalid file pointers.\n");
        return FAILURE;
    }

    unsigned char buffer[COPY_BUFFER_SIZE];
    size_t bytes_read;

    while ((bytes_read = fread(buffer, 1,
                               sizeof(buffer), src)) > 0)
    {
        if (fwrite(buffer, 1, bytes_read, dest) != bytes_read)
        {
            perror("[ERROR] Unable to write destination file");
            return FAILURE;
        }
    }

    if (ferror(src))
    {
        perror("[ERROR] Unable to read source file");
        return FAILURE;
    }

    return SUCCESS;
}

void encode_big_endian(uint32_t size, unsigned char *bytes)
{
    bytes[0] = (unsigned char)((size >> 24) & 0xFF);
    bytes[1] = (unsigned char)((size >> 16) & 0xFF);
    bytes[2] = (unsigned char)((size >> 8) & 0xFF);
    bytes[3] = (unsigned char)(size & 0xFF);
}

/* Encode a 28-bit integer into four synchsafe bytes */
Status encode_synchsafe(uint32_t size, unsigned char *bytes)
{
    /* Validate output buffer */
    if (bytes == NULL)
    {
        fprintf(stderr, "[ERROR] Invalid synchsafe buffer.\n");
        return FAILURE;
    }

    if (size > MAX_SYNCHSAFE_SIZE)
    {
        fprintf(stderr,
                "[ERROR] Tag size exceeds synchsafe limit.\n");

        return FAILURE;
    }

    bytes[0] = (unsigned char)((size >> 21) & 0x7F);
    bytes[1] = (unsigned char)((size >> 14) & 0x7F);
    bytes[2] = (unsigned char)((size >> 7) & 0x7F);
    bytes[3] = (unsigned char)(size & 0x7F);

    return SUCCESS;
}

/* Write the specified number of zero padding bytes */
Status write_padding(FILE *dest, long padding_size)
{
    if (dest == NULL || padding_size < 0)
    {
        fprintf(stderr, "[ERROR] Invalid padding parameters.\n");
        return FAILURE;
    }

    /* Initialize the entire buffer with zero bytes */
    unsigned char buffer[COPY_BUFFER_SIZE] = {0};

    while (padding_size > 0)
    {
        /* Calculate the current padding chunk */
        size_t chunk = (padding_size > COPY_BUFFER_SIZE)
                           ? COPY_BUFFER_SIZE
                           : (size_t)padding_size;

        if (fwrite(buffer, 1, chunk, dest) != chunk)
        {
            perror("[ERROR] Unable to write padding");
            return FAILURE;
        }

        padding_size -= (long)chunk;
    }

    return SUCCESS;
}

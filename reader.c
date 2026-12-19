
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#include "reader.h"
#include "utils.h"

#include "id3.h"

/* Frame ID and display name mapping */
typedef struct
{
    char frameId[5];
    char display_name[20];

} ID_Map;

/* MP3 reader context */
typedef struct
{
    const char *file_name;
    FILE *fp;
    long file_size;

    ID3_Header header;

} ReaderInfo;

static const ID_Map map[] = {
    {"TIT2", "Title"},
    {"TPE1", "Artist"},
    {"TALB", "Album"},
    {"TYER", "Year"},
    {"TCON", "Genre"},
    {"TCOM", "Composer"},
    {"TPUB", "Publisher"},
    {"TRCK", "Track Number"}};

static const char *const picture_types[] = {
    "Other",
    "32x32 File Icon",
    "Other File Icon",
    "Front Cover",
    "Back Cover",
    "Leaflet Page",
    "Media",
    "Lead Artist",
    "Artist",
    "Conductor",
    "Band / Orchestra",
    "Composer",
    "Lyricist / Text Writer",
    "Recording Location",
    "During Recording",
    "During Performance",
    "Movie / Video Screen Capture",
    "A Bright Coloured Fish",
    "Illustration",
    "Band / Artist Logotype",
    "Publisher / Studio Logotype"};

static Status open_mp3_file(ReaderInfo *reader)
{
    reader->fp = fopen(reader->file_name, "rb");

    if (reader->fp == NULL)
    {
        perror("[ERROR] Unable to open file");
        return FAILURE;
    }

    return SUCCESS;
}

static void display_file_info(const ReaderInfo *reader)
{
    printf("\n");
    printf("==================================================\n");
    printf("                  MP3 TAG READER                  \n");
    printf("==================================================\n");

    printf("\n---------------- FILE INFORMATION ----------------\n\n");

    printf("%-25s : %s\n",
           "File Name", reader->file_name);

    printf("%-25s : %ld bytes\n",
           "File Size", reader->file_size);
}

static void display_tag_info(const ReaderInfo *reader)
{
    const ID3_Header *header = &reader->header;

    printf("\n---------------- TAG INFORMATION -----------------\n\n");

    printf("%-25s : %s\n",
           "Tag Identifier", header->identifier);

    printf("%-25s : ID3v2.%u.%u\n",
           "Tag Version",
           (unsigned int)header->major_version,
           (unsigned int)header->revision);

    printf("%-25s : 0x%02X\n",
           "Tag Flags", (unsigned int)header->flags);

    printf("%-25s : %" PRIu32 " bytes\n",
           "Tag Size", header->tag_size);

    printf("%-25s : %ld bytes\n",
           "Total Tag Size", header->tag_end);

    printf("%-25s : %s\n",
           "Unsynchronisation",
           (header->flags & 0x80) ? "Enabled" : "Disabled");

    printf("%-25s : %s\n",
           "Extended Header",
           (header->flags & 0x40) ? "Present" : "Not present");

    printf("%-25s : %s\n",
           "Experimental Indicator",
           (header->flags & 0x20) ? "Yes" : "No");

    printf("\n==================================================\n");
    printf("       [SUCCESS] ID3 HEADER VALIDATED             \n");
    printf("==================================================\n\n");
}

static const char * get_display_name(const char *frame_id)
{
    size_t map_count = sizeof(map) / sizeof(map[0]);

    for (size_t i = 0; i < map_count; i++)
    {
        if (strcmp(frame_id, map[i].frameId) == 0)
            return map[i].display_name;
    }

    return NULL;
}

static Status display_terminated_field(FILE *fp,
                                       uint32_t *remaining,
                                       const char *label,
                                       const char *empty_message)
{
    int field_found = 0;

    printf("%-25s : ", label);

    while (*remaining > 0)
    {
        int ch = getc(fp);

        if (ch == EOF)
        {
            fprintf(stderr,
                    "\n[ERROR] Unable to read %s.\n", label);

            return FAILURE;
        }

        (*remaining)--;

        if (ch == '\0')
        {
            if (!field_found)
            {
                printf("%s", empty_message);
            }

            printf("\n");

            return SUCCESS;
        }

        putchar(ch);
        field_found = 1;
    }

    fprintf(stderr,
            "\n[ERROR] Missing terminator for %s.\n", label);

    return FAILURE;
}

static Status decode_text_frame(FILE *fp,
                         const Frame_Header *frame,
                         const char *display_name)
{
    if (frame->format_flags & 0xE0)
    {
        printf("%-25s : Unsupported frame format\n",
               display_name);

        return UNSUPPORTED;
    }

    /* Read encoding */
    int encoding = getc(fp);

    if (encoding == EOF)
    {
        fprintf(stderr, "[ERROR] Unable to read encoding.\n");
        return FAILURE;
    }

    if (encoding != 0)
    {
        printf("%-25s : Unsupported encoding (%d)\n",
               display_name, encoding);

        return UNSUPPORTED;
    }

    uint32_t text_size = frame->frame_size - 1;

    if (text_size == 0)
    {
        printf("%-25s : Not available\n", display_name);
        return SUCCESS;
    }

    char *text = malloc((size_t)text_size + 1);

    if (text == NULL)
    {
        fprintf(stderr, "[ERROR] Memory allocation failed.\n");
        return FAILURE;
    }

    if (fread(text, 1, text_size, fp) != text_size)
    {
        fprintf(stderr, "[ERROR] Unable to read %s.\n",
                display_name);

        free(text);

        return FAILURE;
    }

    text[text_size] = '\0';

    printf("%-25s : %s\n",
           display_name,
           text[0] == '\0' ? "Not available" : text);

    free(text);

    return SUCCESS;
}

static Status decode_comment_frame(FILE *fp,
                            const Frame_Header *frame)
{
    printf("\n---------------- COMMENT INFORMATION -------------\n\n");

    if (frame->format_flags & 0xE0)
    {
        printf("%-25s : Unsupported frame format\n",
               "Comment");

        return UNSUPPORTED;
    }

    /* Validate minimum frame size */
    if (frame->frame_size < 5)
    {
        fprintf(stderr, "[ERROR] Invalid COMM frame size.\n");
        return FAILURE;
    }

    /* Read encoding */
    int encoding = getc(fp);

    if (encoding == EOF)
    {
        fprintf(stderr, "[ERROR] Unable to read COMM encoding.\n");
        return FAILURE;
    }

    if (encoding != 0)
    {
        printf("%-25s : Unsupported encoding (%d)\n",
               "Comment", encoding);

        return UNSUPPORTED;
    }

    printf("%-25s : ISO-8859-1\n", "Encoding");

    char language[4];

    if (fread(language, 1, 3, fp) != 3)
    {
        fprintf(stderr, "[ERROR] Unable to read comment language.\n");
        return FAILURE;
    }

    language[3] = '\0';

    printf("%-25s : %s\n", "Language", language);

    uint32_t remaining = frame->frame_size - 4;

    if (display_terminated_field(fp, &remaining,
                                 "Description",
                                 "Not available") != SUCCESS)
        return FAILURE;

    uint32_t comment_size = remaining;

    printf("%-25s : %" PRIu32 " bytes\n",
           "Comment Size", comment_size);

    printf("%-25s : ", "Comment");

    int comment_found = 0;

    for (uint32_t i = 0; i < comment_size; i++)
    {
        int ch = getc(fp);

        if (ch == EOF)
        {
            fprintf(stderr, "\n[ERROR] Unable to read comment.\n");
            return FAILURE;
        }

        if (ch != '\0')
        {
            putchar(ch);
            comment_found = 1;
        }
    }

    if (!comment_found)
    {
        printf("Not available");
    }

    printf("\n");

    return SUCCESS;
}

static Status decode_picture_frame(FILE *fp,
                            const Frame_Header *frame)
{
    printf("\n---------------- PICTURE INFORMATION -------------\n\n");

    if (frame->format_flags & 0xE0)
    {
        printf("%-25s : Unsupported frame format\n",
               "Picture");

        return UNSUPPORTED;
    }

    /* Validate minimum frame size */
    if (frame->frame_size < 4)
    {
        fprintf(stderr, "[ERROR] Invalid APIC frame size.\n");
        return FAILURE;
    }

    uint32_t remaining = frame->frame_size;

    /* Read encoding */
    int encoding = getc(fp);

    if (encoding == EOF)
    {
        fprintf(stderr, "[ERROR] Unable to read APIC encoding.\n");
        return FAILURE;
    }

    remaining--;

    if (encoding != 0)
    {
        printf("%-25s : Unsupported encoding (%d)\n",
               "Picture", encoding);

        return UNSUPPORTED;
    }

    printf("%-25s : ISO-8859-1\n", "Encoding");

    if (display_terminated_field(fp, &remaining,
                                 "MIME Type",
                                 "Not specified") != SUCCESS)
        return FAILURE;

    if (remaining == 0)
    {
        fprintf(stderr, "[ERROR] Missing picture type.\n");
        return FAILURE;
    }

    int picture_type = getc(fp);

    if (picture_type == EOF)
    {
        fprintf(stderr, "[ERROR] Unable to read picture type.\n");
        return FAILURE;
    }

    remaining--;

    size_t picture_type_count =
        sizeof(picture_types) / sizeof(picture_types[0]);

    if ((size_t)picture_type < picture_type_count)
    {
        printf("%-25s : %s (%d)\n",
               "Picture Type",
               picture_types[picture_type],
               picture_type);
    }
    else
    {
        printf("%-25s : Unknown (%d)\n",
               "Picture Type", picture_type);
    }

    if (display_terminated_field(fp, &remaining,
                                 "Description",
                                 "Not available") != SUCCESS)
        return FAILURE;

    long image_start = ftell(fp);

    if (image_start < 0)
    {
        perror("[ERROR] Unable to locate picture data");
        return FAILURE;
    }

    uint32_t image_size = remaining;

    printf("%-25s : %ld\n",
           "Image Start", image_start);

    printf("%-25s : %" PRIu32 " bytes\n",
           "Image Size", image_size);

    printf("%-25s : %s\n",
           "Picture Data",
           image_size > 0 ? "Available" : "Not available");

    return SUCCESS;
}

static Status read_frames(ReaderInfo *reader)
{
    Frame_Header frame;

    printf("\n---------------- SONG INFORMATION ----------------\n\n");

    while (1)
    {
        Status status = read_frame_header(
            reader->fp,
            &frame,
            reader->header.tag_end);

        if (status == TAG_END)
        {
            break;
        }

        if (status != SUCCESS)
            return FAILURE;

        const char *display_name =
            get_display_name(frame.frame_id);

        status = SUCCESS;

        if (display_name != NULL)
        {
            status = decode_text_frame(
                reader->fp,
                &frame,
                display_name);
        }

        else if (strcmp(frame.frame_id, "COMM") == 0)
        {
            status = decode_comment_frame(
                reader->fp,
                &frame);
        }

        else if (strcmp(frame.frame_id, "APIC") == 0)
        {
            status = decode_picture_frame(
                reader->fp,
                &frame);
        }

        if (status != SUCCESS && status != UNSUPPORTED)
            return FAILURE;

        if (fseek(reader->fp, frame.frame_end, SEEK_SET) != 0)
        {
            perror("[ERROR] Unable to locate next frame");
            return FAILURE;
        }
    }

    return SUCCESS;
}

Status view_mp3_tags(const char *file_name)
{
    ReaderInfo reader = {0};

    reader.file_name = file_name;

    if (open_mp3_file(&reader) != SUCCESS)
        return FAILURE;

    if (get_file_size(reader.fp, &reader.file_size) != SUCCESS)
    {
        fclose(reader.fp);
        return FAILURE;
    }

    Status status = read_id3_header(
        reader.fp,
        &reader.header,
        reader.file_size);

    if (status != SUCCESS)
    {
        fclose(reader.fp);
        return status;
    }

    display_file_info(&reader);
    display_tag_info(&reader);

    status = read_frames(&reader);

    if (fclose(reader.fp) != 0)
    {
        perror("[ERROR] Unable to close file");
        return FAILURE;
    }

    if (status != SUCCESS)
        return status;

    printf("\n==================================================\n");
    printf("          [SUCCESS] TAG READING COMPLETED          \n");
    printf("==================================================\n\n");

    return SUCCESS;
}

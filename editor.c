
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <limits.h>

#include "editor.h"
#include "utils.h"

/* Editor context */
typedef struct
{
    /* File information */
    const char *source_name;
    const char *output_name;

    FILE *src;
    FILE *dest;

    long file_size;

    /* Editing information */
    char target_frame_id[5];
    const char *new_value;

    /* Existing ID3 and target frame information */
    ID3_Header header;
    Frame_Header target_frame;

    /* Frame size information */
    uint32_t old_frame_size;
    uint32_t new_frame_size;

    int64_t size_diff;

    /* Padding information */
    long padding_start;
    long old_padding;
    long new_padding;

    /* Updated tag information */
    uint32_t new_tag_size;
    long tag_growth;
    long new_tag_end;

} EditorInfo;

/* Locate target frame and determine existing padding */
static Status locate_target_frame(EditorInfo *editor)
{
    if (editor == NULL || editor->src == NULL)
    {
        fprintf(stderr, "[ERROR] Invalid editor context.\n");
        return FAILURE;
    }

    Frame_Header frame;

    int target_found = 0;

    if (fseek(editor->src, ID3_HEADER_SIZE, SEEK_SET) != 0)
    {
        perror("[ERROR] Unable to locate first frame");
        return FAILURE;
    }

    while (1)
    {
        Status status = read_frame_header(
            editor->src,
            &frame,
            editor->header.tag_end);

        if (status == TAG_END)
        {
            editor->padding_start = frame.frame_start;

            editor->old_padding =
                editor->header.tag_end -
                editor->padding_start;

            break;
        }

        if (status != SUCCESS)
            return status;

        /* Do not silently violate tag-alter preservation policies. */
        if (strcmp(frame.frame_id, editor->target_frame_id) != 0 &&
            (frame.status_flags & 0x80))
        {
            fprintf(stderr, "[ERROR] Unsupported preservation policy in %s.\n",
                    frame.frame_id);
            return UNSUPPORTED;
        }

        if (strcmp(frame.frame_id,
                   editor->target_frame_id) == 0)
        {
            if (target_found)
            {
                fprintf(stderr,
                        "[ERROR] Multiple %s frames found.\n",
                        frame.frame_id);

                return FAILURE;
            }

            if (frame.format_flags & 0xE0)
            {
                fprintf(stderr,
                        "[ERROR] Unsupported target frame format.\n");

                return UNSUPPORTED;
            }

            /* Reject read-only target frames */
            if (frame.status_flags & 0x20)
            {
                fprintf(stderr,
                        "[ERROR] Target frame is marked read-only.\n");

                return UNSUPPORTED;
            }

            /* Read the existing text encoding */
            int encoding = getc(editor->src);

            if (encoding == EOF)
            {
                fprintf(stderr,
                        "[ERROR] Unable to read target encoding.\n");

                return FAILURE;
            }

            if (encoding != 0)
            {
                fprintf(stderr,
                        "[ERROR] Unsupported target encoding: %d\n",
                        encoding);

                return UNSUPPORTED;
            }

            editor->target_frame = frame;

            editor->old_frame_size = frame.frame_size;

            target_found = 1;
        }

        if (fseek(editor->src,
                  frame.frame_end, SEEK_SET) != 0)
        {
            perror("[ERROR] Unable to locate next frame");
            return FAILURE;
        }
    }

    if (!target_found)
    {
        fprintf(stderr,
                "[ERROR] Target frame %s not found.\n",
                editor->target_frame_id);

        return FAILURE;
    }

    return SUCCESS;
}

/* Calculate updated frame size, padding and tag size */
static Status calculate_edit_sizes(EditorInfo *editor)
{
    if (editor == NULL || editor->new_value == NULL)
    {
        fprintf(stderr, "[ERROR] Invalid editing parameters.\n");
        return FAILURE;
    }

    if (editor->old_frame_size == 0 ||
        editor->old_padding < 0)
    {
        fprintf(stderr, "[ERROR] Invalid existing frame information.\n");
        return FAILURE;
    }

    size_t text_length = strlen(editor->new_value);

    if (text_length >= MAX_SYNCHSAFE_SIZE)
    {
        fprintf(stderr, "[ERROR] New text is too large.\n");
        return FAILURE;
    }

    for (size_t i = 0; i < text_length; i++)
    {
        if ((unsigned char)editor->new_value[i] > 0x7F)
        {
            fprintf(stderr,
                    "[ERROR] Non-ASCII text is not yet supported.\n");

            return UNSUPPORTED;
        }
    }

    editor->new_frame_size = (uint32_t)text_length + 1;

    /* Calculate signed frame size difference */
    editor->size_diff =
        (int64_t)editor->new_frame_size -
        (int64_t)editor->old_frame_size;

    /* Calculate available padding after editing */
    int64_t available_padding =
        (int64_t)editor->old_padding -
        editor->size_diff;

    int64_t tag_growth = 0;
    int64_t new_padding = available_padding;

    /* Maintain minimum required padding */
    if (available_padding < MIN_PADDING_SIZE)
    {
        new_padding = MIN_PADDING_SIZE;

        tag_growth =
            MIN_PADDING_SIZE - available_padding;
    }

    int64_t new_tag_size =
        (int64_t)editor->header.tag_size + tag_growth;

    /* Validate maximum synchsafe tag size */
    if (new_tag_size > MAX_SYNCHSAFE_SIZE)
    {
        fprintf(stderr,
                "[ERROR] Updated tag exceeds maximum ID3 tag size.\n");

        return FAILURE;
    }

    if (editor->file_size < 0 || tag_growth > LONG_MAX - editor->file_size)
    {
        fprintf(stderr, "[ERROR] Output exceeds supported file offset range.\n");
        return FAILURE;
    }

    editor->new_padding = (long)new_padding;

    editor->tag_growth = (long)tag_growth;

    editor->new_tag_size = (uint32_t)new_tag_size;

    editor->new_tag_end =
        (long)editor->new_tag_size + ID3_HEADER_SIZE;

    return SUCCESS;
}

static void display_edit_info(const EditorInfo *editor)
{
    printf("\nEditing %s: %s\n", editor->target_frame_id, editor->new_value);
    printf("Frame size: %" PRIu32 " -> %" PRIu32 " bytes\n",
           editor->old_frame_size, editor->new_frame_size);
    printf("Padding: %ld -> %ld bytes\n", editor->old_padding, editor->new_padding);
    printf("Tag growth: %ld bytes\n", editor->tag_growth);
    printf("Output: %s\n", editor->output_name);
}

static Status write_updated_id3_header(EditorInfo *editor)
{
    unsigned char header[ID3_HEADER_SIZE];

    if (fseek(editor->src, 0, SEEK_SET) != 0)
    {
        perror("[ERROR] Unable to locate ID3 header");
        return FAILURE;
    }

    if (fread(header, 1, ID3_HEADER_SIZE,
              editor->src) != ID3_HEADER_SIZE)
    {
        fprintf(stderr, "[ERROR] Unable to read ID3 header.\n");
        return FAILURE;
    }

    /* Update the four synchsafe size bytes */
    if (encode_synchsafe(editor->new_tag_size,
                         header + 6) != SUCCESS)
        return FAILURE;

    if (fwrite(header, 1, ID3_HEADER_SIZE,
               editor->dest) != ID3_HEADER_SIZE)
    {
        perror("[ERROR] Unable to write ID3 header");
        return FAILURE;
    }

    return SUCCESS;
}

/* Write a normal ID3v2.3 text frame (encoding 0). */
static Status write_modified_frame(EditorInfo *editor)
{
    unsigned char header[FRAME_HEADER_SIZE];
    memcpy(header, editor->target_frame.frame_id, 4);
    encode_big_endian(editor->new_frame_size, header + 4);
    header[8] = editor->target_frame.status_flags;
    header[9] = editor->target_frame.format_flags;

    size_t length = (size_t)(editor->new_frame_size - 1);
    if (fwrite(header, 1, sizeof(header), editor->dest) != sizeof(header) ||
        putc(0, editor->dest) == EOF ||
        fwrite(editor->new_value, 1, length, editor->dest) != length)
    {
        perror("[ERROR] Unable to write modified frame");
        return FAILURE;
    }
    return SUCCESS;
}

/* Copy remaining original frames, excluding old padding. */

static Status reconstruct_mp3(EditorInfo *editor)
{
    FILE *src = editor->src;
    FILE *dest = editor->dest;
    Frame_Header *frame = &editor->target_frame;

    if (write_updated_id3_header(editor) != SUCCESS)
        return FAILURE;

    /* Source is now positioned immediately after its header. */
    if (copy_bytes(src, dest, frame->frame_start - ID3_HEADER_SIZE) != SUCCESS)
        return FAILURE;
    if (write_modified_frame(editor) != SUCCESS)
        return FAILURE;

    /* Skip the old frame and copy up to the old padding. */
    if (fseek(src, frame->frame_end, SEEK_SET) != 0 ||
        copy_bytes(src, dest, editor->padding_start - frame->frame_end) != SUCCESS)
        return FAILURE;
    if (write_padding(dest, editor->new_padding) != SUCCESS)
        return FAILURE;
    if (ftell(dest) != editor->new_tag_end)
        return FAILURE;

    /* Copy audio and trailing data from the ORIGINAL tag end. */
    if (fseek(src, editor->header.tag_end, SEEK_SET) != 0 ||
        copy_remaining_data(src, dest) != SUCCESS)
        return FAILURE;
    if (ftell(dest) != editor->file_size + editor->tag_growth)
        return FAILURE;
    return SUCCESS;
}

static int is_supported_edit_frame(const char *frame_id)
{
    static const char *const supported_frames[] =
        {
            "TIT2",
            "TPE1",
            "TALB",
            "TYER",
            "TCON",
            "TCOM",
            "TPUB",
            "TRCK"};

    if (frame_id == NULL)
        return 0;

    size_t count =
        sizeof(supported_frames) /
        sizeof(supported_frames[0]);

    for (size_t i = 0; i < count; i++)
    {
        if (strcmp(frame_id, supported_frames[i]) == 0)
            return 1;
    }

    return 0;
}

Status edit_mp3_tags(const char *source_name,
                     const char *output_name,
                     const char *frame_id,
                     const char *new_value)
{
    EditorInfo editor = {0};

    Status status = FAILURE;

    int output_created = 0;

    if (source_name == NULL ||
        output_name == NULL ||
        frame_id == NULL ||
        new_value == NULL)
    {
        fprintf(stderr, "[ERROR] Invalid editing arguments.\n");

        return FAILURE;
    }

    if (source_name[0] == '\0' ||
        output_name[0] == '\0')
    {
        fprintf(stderr, "[ERROR] Empty file name.\n");

        return FAILURE;
    }

    if (strcmp(source_name, output_name) == 0)
    {
        fprintf(stderr,
                "[ERROR] Source and output files must be different.\n");

        return FAILURE;
    }

    if (!is_supported_edit_frame(frame_id))
    {
        fprintf(stderr,
                "[ERROR] Editing frame %s is not supported.\n",
                frame_id);

        return UNSUPPORTED;
    }

    editor.source_name = source_name;
    editor.output_name = output_name;
    editor.new_value = new_value;

    memcpy(editor.target_frame_id, frame_id, 4);
    editor.target_frame_id[4] = '\0';

    editor.src = fopen(source_name, "rb");
    if (editor.src == NULL)
    {
        perror("Unable to open source MP3");
        goto cleanup;
    }

    status = get_file_size(editor.src,
                           &editor.file_size);

    if (status != SUCCESS)
        goto cleanup;

    status = read_id3_header(editor.src,
                             &editor.header,
                             editor.file_size);

    if (status != SUCCESS)
        goto cleanup;

    status = locate_target_frame(&editor);

    if (status != SUCCESS)
        goto cleanup;

    status = calculate_edit_sizes(&editor);

    if (status != SUCCESS)
        goto cleanup;

    display_edit_info(&editor);

    editor.dest = fopen(output_name, "wbx");
    if (editor.dest == NULL)
    {
        perror("Unable to create output MP3");
        status = FAILURE;
        goto cleanup;
    }

    output_created = 1;

    status = reconstruct_mp3(&editor);

cleanup:

    if (editor.dest != NULL)
    {
        if (fclose(editor.dest) == EOF)
        {
            perror("[ERROR] Unable to close output file");

            status = FAILURE;
        }

        editor.dest = NULL;
    }

    if (editor.src != NULL)
    {
        if (fclose(editor.src) == EOF)
        {
            perror("[ERROR] Unable to close source file");

            status = FAILURE;
        }

        editor.src = NULL;
    }

    if (status != SUCCESS && output_created)
    {
        if (remove(editor.output_name) != 0)
        {
            perror("[ERROR] Unable to remove incomplete output");
        }
        else
        {
            printf("[INFO] Incomplete output file removed.\n");
        }
    }

    printf("\n==================================================\n");

    if (status == SUCCESS)
    {
        printf("          [SUCCESS] TAG EDITING COMPLETED\n");
        printf("==================================================\n");

        printf("\nEdited File : %s\n", editor.output_name);

        printf("Original file remains unchanged.\n");
    }
    else
    {
        printf("             [FAILED] TAG EDITING FAILED\n");
        printf("==================================================\n");

        printf("Original file remains unchanged.\n");
    }

    return status;
}

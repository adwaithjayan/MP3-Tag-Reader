/*
 * Name        : ADWAITH JAYAN
 * ID          : 26022_028
 * Project     : MP3 Tag Reader and Editor
 * Description : A command-line application written in C to read
 *               and edit ID3v2.3 metadata of MP3 files, such as
 *               title, artist, album, year, genre and track number.
 *               The edited metadata is saved in a separate MP3 file
 *               without modifying the original file or audio data.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>

#include "reader.h"
#include "editor.h"

#define APP_VERSION "1.0.0"
#define MAX_OUTPUT_ATTEMPTS 1000

typedef struct
{
    const char *option;
    const char *frame_id;
    const char *field_name;
} EditOption;

static const EditOption edit_options[] =
    {
        {"-t", "TIT2", "Title"},
        {"-a", "TPE1", "Artist"},
        {"-A", "TALB", "Album"},
        {"-y", "TYER", "Year"},
        {"-g", "TCON", "Genre"},
        {"-T", "TRCK", "Track Number"},
        {"-C", "TCOM", "Composer"},
        {"-p", "TPUB", "Publisher"}};

/* Display application version */
static void display_version(void)
{
    printf("Application Version : %s\n", APP_VERSION);
    printf("Supported Tag       : ID3v2.3\n");
}

/* Display supported commands */
static void display_help(const char *program)
{
    printf("\nMP3 TAG READER AND EDITOR\n");

    printf("\nUsage:\n");
    printf("  %s <file.mp3>\n", program);
    printf("  %s <option> <value> <file.mp3>\n", program);

    printf("\nOptions:\n");

    for (size_t i = 0;
         i < sizeof(edit_options) / sizeof(edit_options[0]); i++)
    {
        printf("  %s    Edit %s\n",
               edit_options[i].option,
               edit_options[i].field_name);
    }

    printf("  -h    Display help\n");
    printf("  -v    Display version\n");

    printf("\nExample:\n");
    printf("  %s -t \"New Title\" song.mp3\n", program);
}

/* Check MP3 file extension */
static int is_mp3_file(const char *file_name)
{
    const char *ext = strrchr(file_name, '.');

    if (ext == NULL || strlen(ext) != 4)
        return 0;

    return tolower((unsigned char)ext[1]) == 'm' &&
           tolower((unsigned char)ext[2]) == 'p' &&
           ext[3] == '3';
}

/* Find the frame ID for an editing option */
static const char *get_frame_id(const char *option)
{
    for (size_t i = 0;
         i < sizeof(edit_options) / sizeof(edit_options[0]); i++)
    {
        if (strcmp(option, edit_options[i].option) == 0)
            return edit_options[i].frame_id;
    }

    return NULL;
}

/* Generate a separate output filename */
static char *generate_output_name(const char *source)
{
    size_t base_length = strlen(source) - 4;
    size_t capacity = strlen(source) + 32;

    char *output = malloc(capacity);

    if (output == NULL)
    {
        fprintf(stderr, "[ERROR] Memory allocation failed.\n");
        return NULL;
    }

    memcpy(output, source, base_length);

    for (int i = 0; i < MAX_OUTPUT_ATTEMPTS; i++)
    {
        if (i == 0)
            snprintf(output + base_length,
                     capacity - base_length, "_edited.mp3");
        else
            snprintf(output + base_length,
                     capacity - base_length, "_edited_%d.mp3", i);

        FILE *fp = fopen(output, "rb");

        if (fp != NULL)
        {
            fclose(fp);
            continue;
        }

        if (errno == ENOENT)
            return output;

        perror("[ERROR] Output filename");
        free(output);
        return NULL;
    }

    fprintf(stderr, "[ERROR] No available output filename.\n");
    free(output);
    return NULL;
}

int main(int argc, char *argv[])
{
    /* Help, version and view operations */
    if (argc == 2)
    {
        if (strcmp(argv[1], "-h") == 0 ||
            strcmp(argv[1], "--help") == 0)
        {
            display_help(argv[0]);
            return EXIT_SUCCESS;
        }

        if (strcmp(argv[1], "-v") == 0 ||
            strcmp(argv[1], "--version") == 0)
        {
            display_version();
            return EXIT_SUCCESS;
        }

        if (is_mp3_file(argv[1]))
            return view_mp3_tags(argv[1]) == SUCCESS
                       ? EXIT_SUCCESS
                       : EXIT_FAILURE;

        fprintf(stderr, "[ERROR] Invalid filename or option.\n");
        return EXIT_FAILURE;
    }

    /* Edit operation */
    if (argc == 4)
    {
        const char *frame_id = get_frame_id(argv[1]);

        if (frame_id == NULL)
        {
            fprintf(stderr, "[ERROR] Invalid editing option.\n");
            return EXIT_FAILURE;
        }

        if (!is_mp3_file(argv[3]))
        {
            fprintf(stderr, "[ERROR] Invalid MP3 filename.\n");
            return EXIT_FAILURE;
        }

        char *output = generate_output_name(argv[3]);

        if (output == NULL)
            return EXIT_FAILURE;

        Status status = edit_mp3_tags(
            argv[3], output, frame_id, argv[2]);

        free(output);

        return status == SUCCESS
                   ? EXIT_SUCCESS
                   : EXIT_FAILURE;
    }

    fprintf(stderr, "[ERROR] Invalid arguments.\n");
    display_help(argv[0]);

    return EXIT_FAILURE;
}

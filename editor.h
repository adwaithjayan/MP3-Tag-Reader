
#ifndef EDITOR_H
#define EDITOR_H

#include <stdio.h>
#include <stdint.h>

#include "common.h"
#include "id3.h"

/* Minimum padding retained after editing */
#define MIN_PADDING_SIZE 10

/* Main editing operation */
Status edit_mp3_tags(const char *source_name,
                     const char *output_name,
                     const char *frame_id,
                     const char *new_value);

#endif

# MP3 Tag Reader and Editor

![Language](https://img.shields.io/badge/Language-C-blue)
![Standard](https://img.shields.io/badge/Standard-C11-blue)
![ID3](https://img.shields.io/badge/ID3-v2.3-green)

## Overview

A command-line application written in C to read and edit ID3v2.3 metadata in MP3 files. The project demonstrates binary file handling, structures, pointers, dynamic memory allocation, bitwise operations and modular programming.

Edited metadata is saved in a separate MP3 file without modifying the original file, audio data or embedded artwork.

## Features

- Display MP3 metadata, including title, artist, album, year, genre, track number, composer and publisher.
- Read comment and embedded picture information.
- Edit existing supported ASCII text frames.
- Automatically generate unique output filenames.
- Preserve original audio data and embedded artwork.
- Reuse existing tag padding and expand the tag when necessary.
- Retain at least 10 bytes of padding after editing.
- Validate file headers, frame sizes and command-line arguments.
- Display help and application version information.

## Requirements

- GCC or a compatible C11 compiler
- GNU Make
- A terminal (Linux or WSL recommended)

## Compilation

Open a terminal in the project directory and run:

```bash
make
```

Alternatively, compile manually:

```bash
gcc  main.c reader.c editor.c id3.c utils.c -o mp3_tag
```

To remove the compiled executable:

```bash
make clean
```

## Usage

### View metadata

```bash
./mp3_tag hi.mp3
```

### Edit metadata

```bash
./mp3_tag <option> <new_value> <file.mp3>
```

For example:

```bash
./mp3_tag -t "New Title" hi.mp3
```

The edited file is saved as `hi_edited.mp3`. If that filename already exists, the application tries numbered filenames such as `hi_edited_1.mp3`.

View the updated metadata:

```bash
./mp3_tag hi_edited.mp3
```

### Command-line options

| Option | Description | ID3 frame |
| :--- | :--- | :--- |
| `-t` | Edit title | `TIT2` |
| `-a` | Edit artist | `TPE1` |
| `-A` | Edit album | `TALB` |
| `-y` | Edit year | `TYER` |
| `-g` | Edit genre | `TCON` |
| `-T` | Edit track number | `TRCK` |
| `-C` | Edit composer | `TCOM` |
| `-p` | Edit publisher | `TPUB` |
| `-h`, `--help` | Display help | — |
| `-v`, `--version` | Display version | — |

### Version information

```bash
./mp3_tag -v
```

```text
Application Version : 1.0.0
Supported Tag       : ID3v2.3
```

## Project structure

```text
MP3-Tag-Reader/
├── main.c       # Command-line argument handling
├── reader.c     # Metadata reading and display
├── reader.h
├── editor.c     # Metadata editing and file reconstruction
├── editor.h
├── id3.c        # ID3 header and frame parsing
├── id3.h
├── utils.c      # Binary file and size conversion utilities
├── utils.h
├── common.h     # Shared status definitions
├── Makefile     # Build instructions
└── README.md    # Project documentation
```

## How it works

An ID3v2.3-tagged MP3 file has the following simplified layout:

```text
+------------+----------------+---------+-------------------+
| ID3 Header | Metadata Frames| Padding | Audio / Tail Data |
+------------+----------------+---------+-------------------+
```

### Reading

1. Open the MP3 file in binary read mode.
2. Validate the ID3 header and decode the synchsafe tag size.
3. Read frame headers and decode their big-endian sizes.
4. Identify supported frames and display their contents.
5. Skip unsupported frames using their declared sizes.

### Editing

1. Locate the target frame and determine the available padding.
2. Calculate the new frame size and required tag size.
3. Create a separate output file without overwriting existing files.
4. Write the updated ID3 header and copy unchanged frames.
5. Write the modified frame and remaining padding.
6. Copy the original audio and trailing data without modification.

When the existing padding is insufficient, the tag is expanded. When the edited text becomes shorter, the unused space becomes padding.

## C programming concepts used

- Structures and enumerations
- Pointers and arrays
- Dynamic memory allocation
- Binary file handling (`fopen`, `fread`, `fwrite`, `fseek`, `ftell`)
- Bitwise operations and byte-order conversion
- Synchsafe integer encoding and decoding
- Command-line arguments
- Error handling and modular programming

## Testing

If the regression test script is included in your project directory, run it using Python 3:

```bash
make
./mp3_tag
```

## Current limitations

- Supports ID3v2.3 tags only.
- Text editing is limited to existing supported frames and ASCII input.
- Comment and picture information can be read, but comment editing and image extraction are not implemented in the integrated application.
- Tags using unsynchronisation or extended headers are not supported.
- The application validates tag structure, not the complete MPEG audio stream.

## Future enhancements

- Comment frame editing.
- Insertion of missing metadata frames.
- Embedded artwork extraction.
- Unicode text support.
- Support for ID3v1, ID3v1.1, ID3v2.2 and ID3v2.4.

## Reference

- [ID3v2.3 specification](https://id3.org/id3v2.3.0)

## Author

**Adwaith jayan**

Developed as part of the Embedded Systems training project at Emertxe.

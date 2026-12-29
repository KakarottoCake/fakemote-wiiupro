#pragma once
// The files built into the program: see gen_embedded.py and the Makefile
struct EmbeddedFile {
    const char* name;
    const unsigned char* data;
    unsigned size;
};
extern const EmbeddedFile embedded_files[];
extern const unsigned embedded_count;

/*
 * rd_frame_file.h  Frames saved with MVC2_RDSAVE (rd_soft.c's save_frame), read back for the tools
 */

#ifndef RD_FRAME_FILE_H
#define RD_FRAME_FILE_H

#include <stdint.h>

/* the colours of a saved frame: its first four bytes say how many, whatever RD_PALETTE is in the build that reads it */
#define RDF1_PALETTE 1024
#define RDF2_PALETTE 4096

/* into rd_frame, rd_fog, rd_palette and the textures; colours past RD_PALETTE are left out */
int rd_frame_load(const char* name);
void rd_frame_write_ppm(const char* name, const uint32_t* frame);

#endif

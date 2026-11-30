#ifndef MAP_CREATOR_H
#define MAP_CREATOR_H

#include <stdio.h>

/* Read commands from in. show and preview write to out. Diagnostics
 * go to err. 0 when the session ends cleanly.
 */
int map_creator_run(FILE *in, FILE *out, FILE *err);

#endif

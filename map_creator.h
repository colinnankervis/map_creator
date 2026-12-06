#ifndef MAP_CREATOR_H
#define MAP_CREATOR_H

#include <stdio.h>

/* Read the preview file and write outdir/scaffold and
 * outdir/leaf/0.str through leaf/15.str. 0 when every file is
 * in place.
 */
int map_creator_batch(const char *previews, const char *outdir, FILE *err);

#endif

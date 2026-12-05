/* Paint a 10 by 10 coarse grid and write one Ruleset 6 STR6 leaf.
 * docs/architecture/map-creator.md.
 */
#include "map_creator.h"

#include "rulesets/ruleset6.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COARSE 10u
#define BLOCK 20u

struct studio {
	uint64_t seed;
	uint8_t paint[COARSE * COARSE];
	unsigned char *bytes;
	size_t nbytes;
};

static char terrain_letter(uint8_t t)
{
	if (t == PROTO_TERRAIN_WATER)
		return 'W';
	if (t == PROTO_TERRAIN_COAST)
		return 'C';
	if (t == PROTO_TERRAIN_PLAINS)
		return 'P';
	if (t == PROTO_TERRAIN_FOREST)
		return 'F';
	if (t == PROTO_TERRAIN_MOUNTAIN)
		return 'M';
	return '.';
}

static int terrain_of(const char *s, uint8_t *out)
{
	if (s == NULL || s[0] == '\0' || s[1] == '\0') {
		if (s != NULL && (s[0] == 'W' || s[0] == 'w'))
			*out = PROTO_TERRAIN_WATER;
		else if (s != NULL && (s[0] == 'C' || s[0] == 'c'))
			*out = PROTO_TERRAIN_COAST;
		else if (s != NULL && (s[0] == 'P' || s[0] == 'p'))
			*out = PROTO_TERRAIN_PLAINS;
		else if (s != NULL && (s[0] == 'F' || s[0] == 'f'))
			*out = PROTO_TERRAIN_FOREST;
		else if (s != NULL && (s[0] == 'M' || s[0] == 'm'))
			*out = PROTO_TERRAIN_MOUNTAIN;
		else
			return -1;
		return 0;
	}
	if (strcasecmp(s, "water") == 0)
		*out = PROTO_TERRAIN_WATER;
	else if (strcasecmp(s, "coast") == 0)
		*out = PROTO_TERRAIN_COAST;
	else if (strcasecmp(s, "plains") == 0)
		*out = PROTO_TERRAIN_PLAINS;
	else if (strcasecmp(s, "forest") == 0)
		*out = PROTO_TERRAIN_FOREST;
	else if (strcasecmp(s, "mountain") == 0)
		*out = PROTO_TERRAIN_MOUNTAIN;
	else
		return -1;
	return 0;
}

static int coarse_ok(unsigned x, unsigned y)
{
	return x < COARSE && y < COARSE;
}

static void cmd_show(const struct studio *st, FILE *out)
{
	unsigned y;
	unsigned x;

	for (y = 0; y < COARSE; y++) {
		for (x = 0; x < COARSE; x++)
			fputc(terrain_letter(st->paint[y * COARSE + x]), out);
		fputc('\n', out);
	}
}

/* The letter is the terrain that fills the block. A clump, and the
 * coast band inside a water block, do not change it.
 */
static void cmd_preview(const struct studio *st, FILE *out)
{
	const struct proto_map6_cell *cells;
	unsigned y;
	unsigned x;

	if (st->bytes == NULL) {
		return;
	}
	cells = (const struct proto_map6_cell *)(st->bytes + 64 + sizeof(struct proto_map6_chunk));
	for (y = 0; y < COARSE; y++) {
		for (x = 0; x < COARSE; x++) {
			unsigned count[6] = { 0 };
			unsigned by;
			unsigned bx;
			unsigned best = 0;
			unsigned t;

			for (by = 0; by < BLOCK; by++) {
				for (bx = 0; bx < BLOCK; bx++) {
					uint32_t id = cells[(y * BLOCK + by) * 200u +
							   (x * BLOCK + bx)]
							      .terrain_id;

					if (id < 6u)
						count[id]++;
				}
			}
			for (t = 1; t < 6u; t++) {
				if (count[t] > count[best])
					best = t;
			}
			fputc(terrain_letter((uint8_t)best), out);
		}
		fputc('\n', out);
	}
}

static int cmd_generate(struct studio *st, const struct sim_ruleset *rs, int noise, FILE *err)
{
	unsigned char *bytes = NULL;
	size_t n = 0;
	int rc;

	rc = rs->generate(st->seed, 0, noise ? NULL : st->paint, NULL, NULL, NULL, NULL, &bytes, &n);
	if (rc != 0 || bytes == NULL) {
		fprintf(err, "map_creator: generate failed\n");
		free(bytes);
		return -1;
	}
	free(st->bytes);
	st->bytes = bytes;
	st->nbytes = n;
	return 0;
}

static int cmd_write(const struct studio *st, const char *path, FILE *err)
{
	FILE *fp;

	if (st->bytes == NULL) {
		fprintf(err, "map_creator: generate first\n");
		return -1;
	}
	fp = fopen(path, "wb");
	if (fp == NULL) {
		fprintf(err, "map_creator: cannot write %s\n", path);
		return -1;
	}
	if (fwrite(st->bytes, 1, st->nbytes, fp) != st->nbytes) {
		fprintf(err, "map_creator: short write %s\n", path);
		fclose(fp);
		return -1;
	}
	if (fclose(fp) != 0) {
		fprintf(err, "map_creator: cannot close %s\n", path);
		return -1;
	}
	return 0;
}

int map_creator_run(FILE *in, FILE *out, FILE *err)
{
	const struct sim_ruleset *rs = sim_ruleset6_export();
	struct studio st;
	char line[256];

	if (rs == NULL || rs->generate == NULL || rs->version != SIM_RULESET_VERSION) {
		fprintf(err, "map_creator: ruleset export\n");
		return 1;
	}
	memset(&st, 0, sizeof st);
	st.seed = 1;
	while (fgets(line, sizeof line, in) != NULL) {
		char word[16];
		char arg[16];
		char path[256];
		unsigned x = 0;
		unsigned y = 0;
		unsigned x1 = 0;
		unsigned y1 = 0;
		unsigned long long seed = 0;
		uint8_t terrain = 0;
		int n;

		n = sscanf(line, "%15s", word);
		if (n != 1)
			continue;
		if (strcmp(word, "quit") == 0 || strcmp(word, "exit") == 0)
			break;
		if (strcmp(word, "show") == 0) {
			cmd_show(&st, out);
			continue;
		}
		if (strcmp(word, "preview") == 0) {
			if (st.bytes == NULL)
				fprintf(err, "map_creator: generate first\n");
			else
				cmd_preview(&st, out);
			continue;
		}
		if (strcmp(word, "generate") == 0) {
			cmd_generate(&st, rs, 0, err);
			continue;
		}
		if (strcmp(word, "noise") == 0) {
			cmd_generate(&st, rs, 1, err);
			continue;
		}
		if (strcmp(word, "seed") == 0) {
			if (sscanf(line, "%15s %llu", word, &seed) != 2)
				fprintf(err, "map_creator: seed N\n");
			else
				st.seed = (uint64_t)seed;
			continue;
		}
		if (strcmp(word, "paint") == 0) {
			if (sscanf(line, "%15s %u %u %15s", word, &x, &y, arg) != 4 ||
			    !coarse_ok(x, y) || terrain_of(arg, &terrain) != 0)
				fprintf(err, "map_creator: paint x y T\n");
			else
				st.paint[y * COARSE + x] = terrain;
			continue;
		}
		if (strcmp(word, "rect") == 0) {
			unsigned ix;
			unsigned iy;

			if (sscanf(line, "%15s %u %u %u %u %15s", word, &x, &y, &x1, &y1, arg) != 6 ||
			    !coarse_ok(x, y) || !coarse_ok(x1, y1) || x > x1 || y > y1 ||
			    terrain_of(arg, &terrain) != 0) {
				fprintf(err, "map_creator: rect x0 y0 x1 y1 T\n");
				continue;
			}
			for (iy = y; iy <= y1; iy++) {
				for (ix = x; ix <= x1; ix++)
					st.paint[iy * COARSE + ix] = terrain;
			}
			continue;
		}
		if (strcmp(word, "write") == 0) {
			if (sscanf(line, "%15s %255s", word, path) != 2)
				fprintf(err, "map_creator: write path\n");
			else
				cmd_write(&st, path, err);
			continue;
		}
		fprintf(err, "map_creator: unknown command\n");
	}
	free(st.bytes);
	return 0;
}

#ifndef MAP_CREATOR_NO_MAIN
int main(void)
{
	return map_creator_run(stdin, stdout, stderr) == 0 ? 0 : 1;
}
#endif

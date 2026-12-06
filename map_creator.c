/* Read sixteen previews and write a scaffold plus one STR6 per leaf.
 * docs/architecture/map-creator.md.
 */
#include "map_creator.h"

#include "rulesets/ruleset6.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define LEAVES_WIDE 4
#define LEAF_COUNT 16
#define COARSE 10
#define PREVIEW 100

static int read_line(FILE *fp, char *buf, size_t cap)
{
	size_t n;

	if (fgets(buf, (int)cap, fp) == NULL)
		return -1;
	n = strlen(buf);
	if (n == 0 || buf[n - 1] != '\n')
		return -1;
	buf[n - 1] = '\0';
	if (n >= 2 && buf[n - 2] == '\r')
		return -1;
	return 0;
}

static int parse_seed(const char *line, uint64_t *seed)
{
	char *end = NULL;
	unsigned long long v;

	if (line[0] < '0' || line[0] > '9')
		return -1;
	errno = 0;
	v = strtoull(line, &end, 10);
	if (errno != 0 || end == line || *end != '\0')
		return -1;
	*seed = (uint64_t)v;
	return 0;
}

static int terrain_letter(char c, uint8_t *out)
{
	if (c == 'W')
		*out = PROTO_TERRAIN_WATER;
	else if (c == 'C')
		*out = PROTO_TERRAIN_COAST;
	else if (c == 'P')
		*out = PROTO_TERRAIN_PLAINS;
	else if (c == 'F')
		*out = PROTO_TERRAIN_FOREST;
	else if (c == 'M')
		*out = PROTO_TERRAIN_MOUNTAIN;
	else
		return -1;
	return 0;
}

static int parse_previews(FILE *fp, uint64_t *seed, uint8_t paint[LEAF_COUNT][PREVIEW], FILE *err)
{
	char line[64];
	int leaf;
	int row;

	if (read_line(fp, line, sizeof line) != 0 || parse_seed(line, seed) != 0) {
		fprintf(err, "map_creator: seed line\n");
		return -1;
	}
	for (leaf = 0; leaf < LEAF_COUNT; leaf++) {
		int col;

		if (leaf > 0) {
			if (read_line(fp, line, sizeof line) != 0 || line[0] != '\0') {
				fprintf(err, "map_creator: blank line before leaf %d\n", leaf);
				return -1;
			}
		}
		for (row = 0; row < COARSE; row++) {
			if (read_line(fp, line, sizeof line) != 0 || strlen(line) != COARSE) {
				fprintf(err, "map_creator: leaf %d row %d\n", leaf, row);
				return -1;
			}
			for (col = 0; col < COARSE; col++) {
				if (terrain_letter(line[col], &paint[leaf][row * COARSE + col]) != 0) {
					fprintf(err, "map_creator: leaf %d row %d\n", leaf, row);
					return -1;
				}
			}
		}
	}
	if (read_line(fp, line, sizeof line) == 0) {
		fprintf(err, "map_creator: extra input\n");
		return -1;
	}
	return 0;
}

/* y = 0 is south. Index 0 of a north or south row is west.
 * Index 0 of an east or west column is south.
 */
static void facing(const uint8_t paint[LEAF_COUNT][PREVIEW], int lx, int ly, uint8_t *north,
		   uint8_t *east, uint8_t *south, uint8_t *west)
{
	int nly = (ly + 1) % LEAVES_WIDE;
	int sly = (ly + LEAVES_WIDE - 1) % LEAVES_WIDE;
	int elx = (lx + 1) % LEAVES_WIDE;
	int wlx = (lx + LEAVES_WIDE - 1) % LEAVES_WIDE;
	int i;

	for (i = 0; i < COARSE; i++) {
		north[i] = paint[nly * LEAVES_WIDE + lx][i];
		south[i] = paint[sly * LEAVES_WIDE + lx][9 * COARSE + i];
		east[i] = paint[ly * LEAVES_WIDE + elx][i * COARSE];
		west[i] = paint[ly * LEAVES_WIDE + wlx][i * COARSE + 9];
	}
}

static int ensure_dir(const char *path, FILE *err)
{
	if (mkdir(path, 0755) == 0 || errno == EEXIST)
		return 0;
	fprintf(err, "map_creator: cannot create %s\n", path);
	return -1;
}

static int path_join(char *dst, size_t cap, const char *dir, const char *name)
{
	int n = snprintf(dst, cap, "%s/%s", dir, name);

	if (n < 0 || (size_t)n >= cap)
		return -1;
	return 0;
}

static int write_file(const char *path, const void *bytes, size_t n, FILE *err)
{
	FILE *fp = fopen(path, "wb");

	if (fp == NULL) {
		fprintf(err, "map_creator: cannot write %s\n", path);
		return -1;
	}
	if (fwrite(bytes, 1, n, fp) != n) {
		fprintf(err, "map_creator: short write %s\n", path);
		fclose(fp);
		remove(path);
		return -1;
	}
	if (fclose(fp) != 0) {
		fprintf(err, "map_creator: cannot close %s\n", path);
		remove(path);
		return -1;
	}
	return 0;
}

static int rename_over(const char *tmp, const char *path, FILE *err)
{
	if (rename(tmp, path) == 0)
		return 0;
	fprintf(err, "map_creator: cannot rename %s\n", path);
	remove(tmp);
	return -1;
}

static void free_leaves(unsigned char **got, int n)
{
	int i;

	for (i = 0; i < n; i++)
		free(got[i]);
}

int map_creator_batch(const char *previews, const char *outdir, FILE *err)
{
	const struct sim_ruleset *rs = sim_ruleset6_export();
	uint8_t paint[LEAF_COUNT][PREVIEW];
	unsigned char *got[LEAF_COUNT];
	size_t glen[LEAF_COUNT];
	unsigned char scaffold[sizeof(struct proto_scaffold6_hdr) + LEAF_COUNT * PREVIEW];
	struct proto_scaffold6_hdr hdr;
	uint64_t seed = 0;
	char path[4096];
	char tmp[4096];
	FILE *fp;
	int i;

	memset(got, 0, sizeof got);
	if (err == NULL)
		return -1;
	if (previews == NULL || outdir == NULL || outdir[0] == '\0') {
		fprintf(err, "map_creator: previews outdir\n");
		return -1;
	}
	if (rs == NULL || rs->generate == NULL || rs->version != SIM_RULESET_VERSION) {
		fprintf(err, "map_creator: ruleset export\n");
		return -1;
	}
	fp = fopen(previews, "r");
	if (fp == NULL) {
		fprintf(err, "map_creator: cannot read %s\n", previews);
		return -1;
	}
	if (parse_previews(fp, &seed, paint, err) != 0) {
		fclose(fp);
		return -1;
	}
	fclose(fp);
	for (i = 0; i < LEAF_COUNT; i++) {
		uint8_t north[COARSE];
		uint8_t east[COARSE];
		uint8_t south[COARSE];
		uint8_t west[COARSE];
		int lx = i % LEAVES_WIDE;
		int ly = i / LEAVES_WIDE;

		facing(paint, lx, ly, north, east, south, west);
		if (rs->generate(seed, (uint32_t)i, paint[i], north, east, south, west, &got[i],
				 &glen[i]) != 0 ||
		    got[i] == NULL) {
			fprintf(err, "map_creator: generate failed\n");
			free_leaves(got, LEAF_COUNT);
			return -1;
		}
	}
	if (ensure_dir(outdir, err) != 0 || path_join(path, sizeof path, outdir, "leaf") != 0 ||
	    ensure_dir(path, err) != 0) {
		free_leaves(got, LEAF_COUNT);
		return -1;
	}
	for (i = 0; i < LEAF_COUNT; i++) {
		char name[64];

		snprintf(name, sizeof name, "leaf/%d.str.tmp", i);
		if (path_join(tmp, sizeof tmp, outdir, name) != 0) {
			free_leaves(got, LEAF_COUNT);
			return -1;
		}
		snprintf(name, sizeof name, "leaf/%d.str", i);
		if (path_join(path, sizeof path, outdir, name) != 0 ||
		    write_file(tmp, got[i], glen[i], err) != 0 || rename_over(tmp, path, err) != 0) {
			free_leaves(got, LEAF_COUNT);
			return -1;
		}
	}
	memset(&hdr, 0, sizeof hdr);
	hdr.magic = PROTO_SCAFFOLD6_MAGIC;
	hdr.version = (uint16_t)PROTO_SCAFFOLD6_VERSION;
	hdr.side = (uint16_t)PROTO_MAP6_SIDE_MAX;
	hdr.seed = seed;
	hdr.leaves_wide = LEAVES_WIDE;
	hdr.branch_tile = 2;
	memset(scaffold, 0, sizeof scaffold);
	memcpy(scaffold, &hdr, sizeof hdr);
	for (i = 0; i < LEAF_COUNT; i++)
		memcpy(scaffold + sizeof hdr + (size_t)i * PREVIEW, paint[i], PREVIEW);
	if (path_join(tmp, sizeof tmp, outdir, "scaffold.tmp") != 0 ||
	    path_join(path, sizeof path, outdir, "scaffold") != 0 ||
	    write_file(tmp, scaffold, sizeof scaffold, err) != 0 || rename_over(tmp, path, err) != 0) {
		free_leaves(got, LEAF_COUNT);
		return -1;
	}
	free_leaves(got, LEAF_COUNT);
	for (i = 0; i < LEAF_COUNT; i++) {
		int lx = i % LEAVES_WIDE;
		int ly = i / LEAVES_WIDE;
		int bx = lx / 2;
		int by = ly / 2;
		int branch = by * (LEAVES_WIDE / 2) + bx;

		printf("%s/leaf/%d.str (%d, %d) branch %d\n", outdir, i, lx, ly, branch);
	}
	printf("%s/scaffold\n", outdir);
	return 0;
}

#ifndef MAP_CREATOR_NO_MAIN
int main(int argc, char **argv)
{
	if (argc != 3) {
		fprintf(stderr, "usage: map_creator previews outdir\n");
		return 1;
	}
	return map_creator_batch(argv[1], argv[2], stderr) == 0 ? 0 : 1;
}
#endif

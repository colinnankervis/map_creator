#include "map_creator.h"

#include "rulesets/ruleset6.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;

static void expect(int cond, const char *what)
{
	if (cond)
		return;
	fprintf(stderr, "fail: %s\n", what);
	fails++;
}

static uint8_t fixture_cell(int lx, int ly, int x, int y)
{
	if (lx == 1)
		return PROTO_TERRAIN_WATER;
	if (lx == 0 && x == 0)
		return PROTO_TERRAIN_WATER;
	if (lx == 3 && ly == 3 && x >= 3 && x <= 6 && y >= 3 && y <= 6)
		return PROTO_TERRAIN_MOUNTAIN;
	if (lx == 2 && ly == 0 && x == 5 && y == 5)
		return PROTO_TERRAIN_COAST;
	if ((x + lx) % 4 == 0 && (y + ly) % 4 == 0)
		return PROTO_TERRAIN_FOREST;
	return PROTO_TERRAIN_PLAINS;
}

static int write_grids(const char *path, int ngrids, int dot)
{
	FILE *fp = fopen(path, "w");
	int g;
	int row;

	if (fp == NULL)
		return -1;
	if (fprintf(fp, "1\n") < 0) {
		fclose(fp);
		return -1;
	}
	for (g = 0; g < ngrids; g++) {
		if (g > 0 && fprintf(fp, "\n") < 0) {
			fclose(fp);
			return -1;
		}
		for (row = 0; row < 10; row++) {
			const char *line = "PPPPPPPPPP\n";

			if (dot && g == 0 && row == 0)
				line = "WWWWWWWWW.\n";
			if (fprintf(fp, "%s", line) < 0) {
				fclose(fp);
				return -1;
			}
		}
	}
	if (fclose(fp) != 0)
		return -1;
	return 0;
}

static int scaffold_absent(const char *dir)
{
	char path[512];

	snprintf(path, sizeof path, "%s/scaffold", dir);
	return access(path, F_OK) != 0;
}

static const struct proto_map6_cell *image_cell(const void *image, uint32_t x, uint32_t y)
{
	const struct proto_map6_cell *cells =
		(const struct proto_map6_cell *)((const char *)image + sizeof(struct proto_map6_chunk));

	return &cells[y * 200u + x];
}

static int read_all(const char *path, unsigned char **bytes, size_t *n)
{
	FILE *fp = fopen(path, "rb");
	long sz;

	if (fp == NULL)
		return -1;
	if (fseek(fp, 0, SEEK_END) != 0) {
		fclose(fp);
		return -1;
	}
	sz = ftell(fp);
	if (sz < 0 || fseek(fp, 0, SEEK_SET) != 0) {
		fclose(fp);
		return -1;
	}
	*bytes = malloc((size_t)sz);
	if (*bytes == NULL) {
		fclose(fp);
		return -1;
	}
	if (fread(*bytes, 1, (size_t)sz, fp) != (size_t)sz) {
		free(*bytes);
		*bytes = NULL;
		fclose(fp);
		return -1;
	}
	fclose(fp);
	*n = (size_t)sz;
	return 0;
}

static void expect_rejected(const char *dir, const char *path, int ngrids, int dot, const char *what)
{
	char *err_buf = NULL;
	size_t err_n = 0;
	FILE *err = open_memstream(&err_buf, &err_n);

	expect(err != NULL, "err stream");
	if (err == NULL)
		return;
	expect(write_grids(path, ngrids, dot) == 0, "write bad fixture");
	expect(map_creator_batch(path, dir, err) != 0, what);
	fclose(err);
	expect(scaffold_absent(dir), "no scaffold");
	free(err_buf);
}

static void check_fixture(const struct sim_ruleset *rs)
{
	char dir[] = "/tmp/mapc-ok-XXXXXX";
	char path[512];
	char *err_buf = NULL;
	size_t err_n = 0;
	FILE *err;
	unsigned char *file = NULL;
	size_t file_n = 0;
	const struct proto_scaffold6_hdr *hdr;
	const uint8_t *preview;
	unsigned char *again = NULL;
	size_t again_n = 0;
	uint8_t north[10];
	uint8_t east[10];
	uint8_t south[10];
	uint8_t west[10];
	int i;
	int x;
	int y;
	void *image = NULL;
	uint64_t nbytes = 0;

	expect(mkdtemp(dir) != NULL, "temp dir");
	err = open_memstream(&err_buf, &err_n);
	expect(err != NULL, "ok err");
	if (err == NULL)
		return;
	expect(map_creator_batch("examples/fixture.txt", dir, err) == 0, "batch");
	fclose(err);
	expect(err_n == 0, "batch errors");
	free(err_buf);
	snprintf(path, sizeof path, "%s/scaffold", dir);
	expect(read_all(path, &file, &file_n) == 0, "read scaffold");
	expect(file_n == sizeof(struct proto_scaffold6_hdr) + 16u * 100u, "scaffold length");
	if (file == NULL)
		return;
	hdr = (const struct proto_scaffold6_hdr *)file;
	expect(hdr->magic == PROTO_SCAFFOLD6_MAGIC, "scf6");
	expect(hdr->version == (uint16_t)PROTO_SCAFFOLD6_VERSION, "version");
	expect(hdr->side == 200u, "side");
	expect(hdr->seed == 1u, "seed");
	expect(hdr->leaves_wide == 4u, "wide");
	expect(hdr->branch_tile == 2u, "tile");
	expect(hdr->reserved == 0u, "reserved");
	preview = file + sizeof *hdr;
	for (i = 0; i < 100; i++)
		expect(preview[1 * 100 + i] == PROTO_TERRAIN_WATER, "leaf 1 water");
	expect(preview[2 * 100 + 5 * 10 + 5] == PROTO_TERRAIN_COAST, "coast cell");
	expect(preview[15 * 100 + 4 * 10 + 4] == PROTO_TERRAIN_MOUNTAIN, "mountain");
	for (y = 0; y < 4; y++) {
		for (x = 0; x < 4; x++) {
			int lx;
			int ly;
			int cx;
			int cy;

			i = y * 4 + x;
			lx = i % 4;
			ly = i / 4;
			for (cy = 0; cy < 10; cy++) {
				for (cx = 0; cx < 10; cx++) {
					if (preview[i * 100 + cy * 10 + cx] !=
					    fixture_cell(lx, ly, cx, cy))
						expect(0, "preview byte");
				}
			}
		}
	}
	for (i = 0; i < 16; i++) {
		const struct proto_map6_chunk *chunk;

		snprintf(path, sizeof path, "%s/leaf/%d.str", dir, i);
		image = NULL;
		expect(rs->load(path, &image, &nbytes) == 0 && image != NULL, "load leaf");
		if (image == NULL)
			continue;
		chunk = image;
		expect(chunk->cell_count == 40000u, "cells");
		expect(chunk->world_gen == 1u, "world gen");
		if (i == 1) {
			expect(image_cell(image, 199, 100)->terrain_id == PROTO_TERRAIN_COAST,
			       "channel coast");
			expect(image_cell(image, 198, 100)->terrain_id == PROTO_TERRAIN_COAST,
			       "channel coast inner");
			expect(image_cell(image, 197, 100)->terrain_id == PROTO_TERRAIN_WATER,
			       "channel water");
			expect(image_cell(image, 100, 100)->terrain_id == PROTO_TERRAIN_WATER,
			       "channel center");
		}
		if (i == 0) {
			expect(image_cell(image, 0, 100)->terrain_id == PROTO_TERRAIN_COAST,
			       "wrap coast");
			expect(image_cell(image, 1, 100)->terrain_id == PROTO_TERRAIN_COAST,
			       "wrap coast inner");
		}
		free(image);
	}
	for (x = 0; x < 10; x++) {
		north[x] = preview[5 * 100 + x];
		south[x] = preview[13 * 100 + 9 * 10 + x];
	}
	for (y = 0; y < 10; y++) {
		east[y] = preview[2 * 100 + y * 10];
		west[y] = preview[0 * 100 + y * 10 + 9];
	}
	expect(rs->generate(1, 1, preview + 100, north, east, south, west, &again, &again_n) == 0 &&
		       again != NULL,
	       "direct generate");
	snprintf(path, sizeof path, "%s/leaf/1.str", dir);
	free(file);
	file = NULL;
	expect(read_all(path, &file, &file_n) == 0, "read leaf 1");
	expect(again != NULL && file != NULL && file_n == again_n && memcmp(file, again, file_n) == 0,
	       "leaf matches generate");
	free(file);
	free(again);
}

int main(void)
{
	const struct sim_ruleset *rs = sim_ruleset6_export();
	char bad_dir[] = "/tmp/mapc-bad-XXXXXX";
	char bad_path[] = "/tmp/mapc-bad-inXXXXXX";
	int fd;

	if (rs == NULL || rs->generate == NULL || rs->load == NULL) {
		fprintf(stderr, "fail: export\n");
		return 1;
	}
	expect(mkdtemp(bad_dir) != NULL, "bad dir");
	fd = mkstemp(bad_path);
	expect(fd >= 0, "bad file");
	if (fd >= 0)
		close(fd);
	expect_rejected(bad_dir, bad_path, 16, 1, "dot rejected");
	expect_rejected(bad_dir, bad_path, 15, 0, "fifteen rejected");
	expect_rejected(bad_dir, bad_path, 17, 0, "seventeen rejected");
	check_fixture(rs);
	if (fails != 0) {
		fprintf(stderr, "%d failed\n", fails);
		return 1;
	}
	printf("map_creator_test ok\n");
	return 0;
}

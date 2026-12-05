#include "map_creator.h"

#include "rulesets/ruleset6.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;

static void expect(int cond, const char *what)
{
	if (cond)
		return;
	fprintf(stderr, "fail: %s\n", what);
	fails++;
}

int main(void)
{
	const char *script =
		"seed 4\n"
		"paint 0 0 W\n"
		"paint 1 0 coast\n"
		"rect 2 2 3 3 F\n"
		"show\n"
		"generate\n"
		"preview\n"
		"write /tmp/map-creator-leaf.str\n"
		"quit\n";
	FILE *in;
	char *out_buf = NULL;
	size_t out_n = 0;
	FILE *out;
	char *err_buf = NULL;
	size_t err_n = 0;
	FILE *err;
	const struct sim_ruleset *rs;
	void *image = NULL;
	uint64_t nbytes = 0;
	const struct proto_map6_chunk *chunk;

	in = fmemopen((void *)script, strlen(script), "r");
	out = open_memstream(&out_buf, &out_n);
	err = open_memstream(&err_buf, &err_n);
	expect(in != NULL && out != NULL && err != NULL, "streams");
	if (in == NULL || out == NULL || err == NULL)
		return 1;
	expect(map_creator_run(in, out, err) == 0, "run");
	fclose(in);
	fclose(out);
	fclose(err);
	expect(out_buf != NULL && out_buf[0] == 'W' && out_buf[1] == 'C', "show water coast");
	expect(strstr(out_buf, "FF") != NULL, "show forest");
	expect(err_n == 0, "no errors");
	free(out_buf);
	free(err_buf);
	out_buf = NULL;
	out_n = 0;
	err_buf = NULL;
	err_n = 0;
	script = "seed 1\n"
		 "generate\n"
		 "preview\n"
		 "quit\n";
	in = fmemopen((void *)script, strlen(script), "r");
	out = open_memstream(&out_buf, &out_n);
	err = open_memstream(&err_buf, &err_n);
	expect(in != NULL && out != NULL && err != NULL, "block streams");
	if (in == NULL || out == NULL || err == NULL)
		return 1;
	expect(map_creator_run(in, out, err) == 0, "block run");
	fclose(in);
	fclose(out);
	fclose(err);
	expect(out_buf != NULL && strcmp(out_buf,
		      "FPFFWPFWWF\n"
		      "PFPPFFPPWF\n"
		      "FWWPWFPPPW\n"
		      "PWFWFPPPWP\n"
		      "PWWWWPFWFF\n"
		      "WFFPFWWWPP\n"
		      "PFPFWWPWFP\n"
		      "FPFPFWFWPF\n"
		      "WFFFPWWFFP\n"
		      "PWFWFWPPWF\n") == 0,
	       "preview block type");
	expect(err_n == 0, "block errors");
	rs = sim_ruleset6_export();
	expect(rs->load("/tmp/map-creator-leaf.str", &image, &nbytes) == 0 && image != NULL, "load");
	if (image != NULL) {
		chunk = image;
		expect(chunk->magic == PROTO_MAP6_MAGIC, "magic");
		expect(chunk->cell_count == 40000u, "cells");
		expect(chunk->world_gen == 4u, "seed");
		free(image);
	}
	free(out_buf);
	free(err_buf);
	if (fails != 0) {
		fprintf(stderr, "%d failed\n", fails);
		return 1;
	}
	printf("map_creator_test ok\n");
	return 0;
}

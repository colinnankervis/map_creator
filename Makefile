# map_creator. Protocol headers and libruleset6 come from the sibling repos.
CC := cc
CFLAGS := -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -I../protocol -I../ruleset/include
RULESET := ../ruleset/build/libruleset6.a

.PHONY: all test clean

all: build/map_creator

build:
	mkdir -p build

$(RULESET): ../ruleset/ruleset6/ruleset6.c ../ruleset/ruleset6/ecs.h
	$(MAKE) -C ../ruleset

build/map_creator: map_creator.c map_creator.h $(RULESET) | build
	$(CC) $(CFLAGS) -o $@ map_creator.c $(RULESET)

build/map_creator_test: map_creator.c map_creator_test.c map_creator.h $(RULESET) | build
	$(CC) $(CFLAGS) -DMAP_CREATOR_NO_MAIN -o $@ map_creator_test.c map_creator.c $(RULESET)

test: build/map_creator_test
	./build/map_creator_test

clean:
	rm -rf build

# Optional game integration test. From the repo root, make -f tests/ow_join.mk test-join
include Makefile

.PHONY: test-join
test-join: $(filter-out src/ow_zones.o src/smw_rtl.o,$(OBJS))
	@mkdir -p tests/bin
	$(CC) $(CFLAGS) -DTEST_SLOTS -c tests/ow_join_integration.c -o tests/bin/join_slots.o
	$(CC) $(CFLAGS) tests/ow_join_integration.c tests/bin/join_slots.o $^ -o tests/bin/join $(LDFLAGS) $(SDLFLAGS) $(COOP_LIBS)
	@set -e; dir=$$(mktemp -d); \
	ln -s "$$PWD/tests/bin/join" "$$dir/smw"; \
	ln -s "$$PWD/smw_assets.dat" "$$PWD/smw.ini" "$$PWD/assets" "$$dir/"; \
	cd "$$dir"; SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy SMW_OW_ZONES_WALK=5 SMW_OW_ARENA=lemmy \
	  ./smw --open-world 1234 --simultaneous-coop 8 & pid=$$!; wait $$pid

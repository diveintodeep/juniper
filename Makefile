# Built for the processor of this machine. To build for any processor of its
# kind, as for a copy that is passed on: make CPU=
CPU = -march=native
CFLAGS = -O3 $(CPU) -Wall -Wextra
LIBS = -lm -pthread
SCENES = $(wildcard src/scenes/*.c)
PARTS = $(addprefix src/,camera.c carparts.c cars.c controls.c draw.c driving.c help.c page.c parallel.c picture.c props.c recording.c scenery.c settings.c text.c vehicles.c weather.c) $(SCENES)
HEADERS = $(addprefix src/,camera.h carparts.h cars.h scenes/scenes.h controls.h deck.h files.h draw.h driving.h page.h parallel.h picture.h props.h recording.h scenery.h settings.h settings_list.h text.h vehicles.h weather.h world.h glyphs.inc)

juniper: src/juniper.c $(PARTS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ src/juniper.c $(PARTS) $(LIBS)

tests/traffic_test: tests/traffic_test.c $(PARTS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ tests/traffic_test.c $(PARTS) $(LIBS)

tests/text_test: tests/text_test.c $(addprefix src/,text.c parallel.c text.h parallel.h glyphs.inc)
	$(CC) $(CFLAGS) -o $@ tests/text_test.c src/text.c src/parallel.c $(LIBS)

tests/camera_test: tests/camera_test.c $(PARTS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ tests/camera_test.c $(PARTS) $(LIBS)

tests/settings_test: tests/settings_test.c $(PARTS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ tests/settings_test.c $(PARTS) $(LIBS)

tests/recording_test: tests/recording_test.c $(addprefix src/,recording.c recording.h files.h)
	$(CC) $(CFLAGS) -o $@ tests/recording_test.c src/recording.c

.PHONY: test glyphs clean install uninstall
test: juniper tests/traffic_test tests/text_test tests/camera_test tests/settings_test tests/recording_test
	tools/check_readme.sh
	./tests/text_test
	./tests/recording_test
	./tests/settings_test
	./tests/camera_test
	./tests/traffic_test

# Measure the characters again, from the font the terminal draws with:
# make glyphs FONT=/path/to/font.ttf (needs Python with Pillow).
glyphs:
	python3 tools/glyph_ink.py $(FONT) > src/glyphs.inc.new
	mv src/glyphs.inc.new src/glyphs.inc

clean:
	rm -f juniper tests/traffic_test tests/text_test tests/camera_test tests/settings_test tests/recording_test

# Where "make install" puts the program: PREFIX/bin/juniper, and what the
# screensaver needs beside it in PREFIX/lib/juniper. Packagers stage it under
# DESTDIR.
PREFIX = $(HOME)/.local
SCREENSAVER = screensaver.sh fill_window.py grayscale_fonts.conf
installed = $(DESTDIR)$(PREFIX)/lib/juniper

install: juniper
	install -d $(DESTDIR)$(PREFIX)/bin $(installed)
	install juniper $(filter-out %.conf,$(SCREENSAVER)) $(installed)
	install -m 644 $(filter %.conf,$(SCREENSAVER)) $(installed)
	ln -sf ../lib/juniper/juniper $(DESTDIR)$(PREFIX)/bin/juniper
	@echo
	@echo "Installed $(PREFIX)/bin/juniper. To use it as a screensaver, see README.md;"
	@echo "the program to give xscreensaver is $(PREFIX)/lib/juniper/screensaver.sh"

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/juniper $(addprefix $(installed)/,juniper $(SCREENSAVER))
	-rmdir $(installed)

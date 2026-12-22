# juniper in a terminal, without installing anything:
#   docker build -t juniper .
#   docker run -it --rm juniper --tour
# To keep the pictures saved with "s", run it as yourself in a folder of yours:
#   docker run -it --rm --user "$(id -u):$(id -g)" -v "$PWD:/out" juniper
#
# A GIF of a drive, without installing anything either:
#   docker build --target gif -t juniper-gif .
#   docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/out" juniper-gif \
#       --tour --scene paris --fps 24 --frames 360 --size 200x56
# which writes juniper.gif into the folder it is run from. Or of a picture
# saved there with "s":
#   docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/out" juniper-gif juniper-12-1.cast
# which writes juniper-12-1.gif beside it.
#
# See README.md for the settings file. The screensaver does not run from
# here: it draws on the screen of the machine, so it is installed there.
#
# The stages:
#   build    compiles the program and runs its tests
#   run      the program alone: what "docker build ." makes
#   agg-*    asciinema's agg, which turns a recording into a GIF, for one
#            kind of processor each
#   gif      the program and agg: records a drive and makes the GIF of it

# The kind of processor the image is built for (amd64, arm64): Docker says.
ARG TARGETARCH

# --- build: compile and test ------------------------------------------------
FROM debian:stable-slim AS build
# A C compiler and make are all it takes: the program uses only the C library.
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
# The sources; .dockerignore leaves out what was built on the machine.
COPY . .
# CPU= builds for any processor, not only the one that builds the image. An
# image is made only if the tests pass.
RUN make CPU= && make CPU= test

# --- run: the program alone -------------------------------------------------
FROM debian:stable-slim AS run
# Nothing but the program: neither the compiler nor the sources.
COPY --from=build /src/juniper /usr/local/bin/juniper
# The settings file is /config/juniper/juniper.conf. Anyone may write there,
# so that the program can make the file for whichever user runs it.
ENV XDG_CONFIG_HOME=/config
RUN mkdir -m 1777 /config
# The program runs in /out, where it saves pictures: a folder of the machine
# given to the container there keeps them. Anyone may write there too.
RUN mkdir -m 1777 /out
WORKDIR /out
# Everything after the image name is an option of juniper.
ENTRYPOINT ["juniper"]

# --- agg-*: the GIF maker, as released, checked against its checksum --------
FROM scratch AS agg-amd64
ADD --checksum=sha256:f111e315cd71056b116302342553dd765b7297579ed511f111d0cedb442aeda6 \
    --chmod=755 https://github.com/asciinema/agg/releases/download/v1.9.0/agg-x86_64-unknown-linux-gnu /agg
FROM scratch AS agg-arm64
ADD --checksum=sha256:2b4be407b97e00e1c313a41d154ced8fa3d02c560c8f47a0db4950a2576444c9 \
    --chmod=755 https://github.com/asciinema/agg/releases/download/v1.9.0/agg-aarch64-unknown-linux-gnu /agg
# The one for the processor the image is built for.
FROM agg-${TARGETARCH} AS agg

# --- gif: record a drive and turn it into a GIF -----------------------------
FROM run AS gif
# agg draws the text itself and needs a font for it: the one the program's
# characters were measured in.
RUN apt-get update && apt-get install -y --no-install-recommends fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*
COPY --from=agg /agg /usr/local/bin/agg
# Given the name of a recording in /out, as of a picture saved with "s",
# turns it into a GIF beside it. Given options of juniper instead, which must
# say how long the drive is with --frames N, records that drive and turns it
# into /out/juniper.gif. The text is small, as on a screen it fills: the GIF
# is about 3.6 pixels wide for a character, 730 for 200 of them.
COPY --chmod=755 <<'EOF' /usr/local/bin/juniper-gif
#!/bin/sh
set -e
to_gif() { agg --quiet --font-family "DejaVu Sans Mono" --font-size 6 "$1" "$2"; }
case "$1" in
*.cast)
    to_gif "/out/$1" "/out/${1%.cast}.gif"
    ;;
*)
    recording=$(mktemp)
    juniper --record "$recording" "$@"
    to_gif "$recording" /out/juniper.gif
    rm "$recording"
    ;;
esac
EOF
# The GIF is written into /out: give the container a folder of yours for it.
ENTRYPOINT ["juniper-gif"]

# What "docker build ." makes when no stage is asked for: the program alone.
FROM run

# juniper in a terminal, without installing anything:
#   docker build -t juniper .
#   docker run -it --rm juniper --tour
# See README.md for the settings file. The screensaver does not run from
# here: it draws on the screen of the machine, so it is installed there.

FROM debian:stable-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
# For any processor, not only the one that builds the image.
RUN make CPU= && make CPU= test

FROM debian:stable-slim
COPY --from=build /src/juniper /usr/local/bin/juniper
# The settings file is /config/juniper/juniper.conf, for whichever user runs it.
ENV XDG_CONFIG_HOME=/config
RUN mkdir -m 1777 /config
ENTRYPOINT ["juniper"]

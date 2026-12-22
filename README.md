# juniper

A Model Y "Juniper" drives itself down an endless, randomly generated road
at night, drawn in the terminal as colored text. It can also run as a
screensaver.

![The car on tour, with the Strip of Las Vegas on the horizon and its searchlights sweeping the sky](docs/tour.gif)

It needs a terminal with 24-bit color. It was built and run on Linux only.

| | |
|---|---|
| ![Hong Kong](docs/hongkong.png) Hong Kong | ![Paris](docs/paris.png) Paris |
| ![Sydney](docs/sydney.png) Sydney | ![Cairo](docs/cairo.png) Cairo |
| ![Neon City in the rain](docs/neon.png) Neon City, in the rain | ![Wormhole](docs/wormhole.png) Wormhole |

Every picture is text: these are 420 columns by 110 rows of characters, made
brighter here than a terminal shows them. There are fifteen places, with rain
and snow where the place has them.

This is an unofficial program made by a fan. It is not affiliated with,
endorsed by or sponsored by Tesla, Inc.; Tesla and Model Y are trademarks of
Tesla, Inc.

There are two ways to get it running:

| | What it needs | What it is for |
|---|---|---|
| [Build it on the machine](#build-it-on-the-machine) | a C compiler and make | everyday use, and the screensaver |
| [Run it in Docker](#run-it-in-docker) | Docker | a look at it without installing anything |

## Build it on the machine

It is written in C and uses nothing but the C library, so a compiler and
make are all it takes. On Debian and Ubuntu:

    sudo apt install gcc make

Then, in this folder:

    make
    ./juniper --tour

| Command | What it does |
|---|---|
| `make` | builds `./juniper` for the processor of this machine |
| `make CPU=` | builds it for any processor of the machine's kind, as for a copy to pass on |
| `make test` | builds and runs the tests |
| `make install` | puts the program in `~/.local/bin`, and what the screensaver needs in `~/.local/lib/juniper` |
| `make install PREFIX=/usr/local` | the same, somewhere else |
| `make uninstall` | takes away what `make install` put there |
| `make clean` | deletes what was built |

After `make install`, `juniper` runs from anywhere if `~/.local/bin` is in
your `PATH`.

## Run it in Docker

Nothing is installed on the machine. In this folder:

    docker build -t juniper .
    docker run -it --rm juniper --tour

Everything after the image name is an option of juniper. The image builds
the program with `make CPU=` and runs the tests while it is built.

To keep settings, give the container a folder of yours for them, and run it
as yourself so the file it writes there is yours:

    mkdir -p ~/.config/juniper
    docker run -it --rm --user "$(id -u):$(id -g)" \
        -v ~/.config/juniper:/config/juniper juniper --tour

To keep the pictures saved with `s`, give it the folder to save them in:

    docker run -it --rm --user "$(id -u):$(id -g)" -v "$PWD:/out" juniper

The screensaver does not run from the image; see
[As a screensaver](#as-a-screensaver).

## Run it

    ./juniper                                   # you hold the camera
    ./juniper --tour                            # the camera films the drive by itself
    ./juniper --scene seoul --weather rain      # a place and a weather
    ./juniper --tour --scene random --weather random --autonomy

`./juniper --help` lists every option, scene and setting. The ones used
most:

| Option | What it does |
|---|---|
| `--scene NAME` | the place to drive through; several with commas between, as in `seoul,paris,neon`, to go round those; or `random` to go round all of them |
| `--weather NAME` | `clear`, `rain` or `snow`, or `random` |
| `--tour` | the camera films the drive by itself |
| `--autonomy` | shows what the car sees and plans |
| `--hide-title` | leaves the scene name out of the picture |
| `--seed N` | the same road again |
| `--fps N` | frames a second (30 unless told otherwise) |
| `--threads N` | how many threads to work on at most (8 unless told otherwise) |
| `--camera-lag N` | the camera turns after the car N seconds late (3 unless told otherwise): later, and bends swing the far background less |

While it runs:

| Key or mouse | What it does |
|---|---|
| drag, arrow keys | orbit the camera around the car |
| wheel | move closer or further away |
| `b` / `w` / `c` | next scene / next weather / next paint color |
| `t` | camera tour on or off |
| `n` | on tour: cut to the next shot |
| `v` | autonomy view on or off |
| `+` / `-` | raise or lower the cruise speed |
| `r` | reset the view |
| space, `p` | pause: the camera still moves, and the keys are listed at the foot of the picture |
| `z` / `x` | a longer or a shorter lens |
| `h` | the text over the picture on or off |
| `s` | save the picture |
| `q` | quit |

## Record it

`--record FILE` shows nothing and writes every frame to a file instead, as
a recording in the format of [asciinema](https://asciinema.org) (asciicast
v2). It takes `--frames N`, how many frames to record:

    ./juniper --tour --scene paris --fps 24 --frames 720 --size 200x56 --record paris.cast

That is 30 seconds. Every frame is in the recording however long it takes
to draw, and the same `--seed` gives the same recording. asciinema plays
the file, and its [agg](https://github.com/asciinema/agg) turns it into a
GIF:

    agg paris.cast paris.gif

Without installing agg, Docker makes the GIF from the same options:

    docker build --target gif -t juniper-gif .
    docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/out" juniper-gif \
        --tour --scene paris --fps 24 --frames 720 --size 200x56

It writes `juniper.gif` into the folder it is run from.

## Take a picture

Pause with space or `p`. The camera still moves: drag to turn it round the
car, turn the wheel for the distance, press `z` and `x` for a longer or a
shorter lens, `h` to take the text off the picture. `s` saves the picture as
it is, without the list of keys at its foot, as `juniper-SEED-1.cast`, then
`-2` and so on, in the folder the program runs in, or in the folder that
`--save-folder DIR` or `save-folder = ~/Pictures/juniper` in the settings
file names; a `--record FILE` named without a folder goes there too. It is
a recording of one frame,
in the same format as `--record` writes. `juniper --show juniper-12-1.cast`
shows it on the terminal again, as it does a recording, until `q` is
pressed; the terminal must be as large as when it was saved. agg makes a GIF
of it:

    agg juniper-12-1.cast picture.gif

or, with Docker, `docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/out" juniper-gif juniper-12-1.cast`.

A recording holds the text of every frame, so a large picture makes a
large file: about 1 MB for a second of 200 by 56 characters.

## Settings

Options on the command line come first. What they do not say is taken from
the settings file, `~/.config/juniper/juniper.conf`, and what that does not
say is as built in. The file is written when it is missing, with every line
switched off by a `#`. A line is `name = value`, the name being an option
without its `--`:

    scene = seoul
    weather = rain
    tour = yes
    fps = 24

Fewer frames a second (`fps`) and fewer threads (`threads`) take less of
the processor.

## As a screensaver

This is for [xscreensaver](https://www.jwz.org/xscreensaver/) on X11, and
it runs on the machine itself, not in Docker: a screensaver draws on the
machine's screen.

```mermaid
flowchart LR
    X[xscreensaver] -- "a window per monitor" --> S[screensaver.sh]
    S -- "puts a terminal in the window" --> A[alacritty]
    A -- "first makes it fill the window" --> F[fill_window.py]
    A -- "then runs" --> J["juniper --tour"]
```

Besides xscreensaver it needs `alacritty`, `python3`, `xwininfo`, `xrandr`
and the font DejaVu Sans Mono. On Debian and Ubuntu:

    sudo apt install xscreensaver alacritty python3 x11-utils x11-xserver-utils fonts-dejavu-core

1. Build and install it on the machine: `make && make install`. It ends by
   naming the program to give xscreensaver,
   `~/.local/lib/juniper/screensaver.sh` unless `PREFIX` says otherwise.
2. In `~/.xscreensaver`, add a line to `programs:` with the full path of
   that program, your home folder written out:

       "Juniper"  /home/you/.local/lib/juniper/screensaver.sh  \n\

3. Pick "Juniper" in `xscreensaver-settings`.

The screensaver runs the installed copy, not the one in this folder. After
changing the source or getting a newer one, build and install it again:

    make && make install

To take it away, remove the line from `~/.xscreensaver` and `make uninstall`.

With several monitors it draws on one, an external monitor if there is one,
and leaves the others black. What it shows there is set at the end of
`screensaver.sh`, and by the settings file.

## License

MIT. See [LICENSE](LICENSE).

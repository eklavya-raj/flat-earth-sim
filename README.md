# Flat Earth Sim

A flat Earth that weighs exactly as much as ours, simulated in C++ and OpenGL. The disc goes from the north pole in the middle to the south pole at the edge (20,015 km), with rock on top, iron in the middle and rock underneath, 1,111 km thick in total. Windows only.

There are a few separate programs in here:

- `build/src`: the collapse. A million chunks of rock and iron with gravity between all of them, pressure, shocks and heat, all running on the GPU. You let go of the disc and watch it turn into a ball.
- `build/water`: the ocean, sliding towards the middle.
- `build/space`: the whole disc seen from space, with the real map, the simulated water and the little flat Earth sun.
- `build/street/src/ground.h`: cars and balls on the ground when "down" leans towards the middle. The street itself is drawn with the renderer from [slow-light-city](https://github.com/eklavya-raj/slow-light-city).
- `checks`: Python scripts that work out the same things a different way.

## Build

You need the Visual Studio 2022 Build Tools. Run `build.cmd` in `build`, `build/water` and `build/space`. Put ffmpeg on your PATH to render videos.

## Map

Download a NASA Blue Marble image (public domain), equirectangular, then:

    cd build
    python make_map.py blue_marble.jpg

That writes `map.raw`, the pole-centred map everything else uses.

## Run

The collapse, like in the video:

    build\flatearth.exe --n 1000000 --fric 0.6 --stat 0.6 --video collapse.mp4

Fewer chunks (`--n 200000`) is a lot faster and does the same thing. `--saveevery` writes save points so you can `--load` one and film again from the middle. Other options are at the bottom of `main.cpp`.

The ocean (from `build/water`), then the view from space (from `build/space`):

    water.exe ocean.bin 24
    space.exe path.txt space.mp4

`path.txt` is camera keys, one per line, e.g.

    fps 30
    size 1920 1080
    end 10
    key t 0 az 222 el 34 dist 46 calm 1
    key t 10 az 222 el 34 dist 50 flat 1 sun 100

## Checks

- `checks/ground.py` works out the pull at every distance from the middle two ways, rings through the volume and just the skin of each layer. They agree to four digits. `ground2.py` uses it for rolling cars, the ocean, the air and the sun.
- `checks/exact_iron.py` compares the collapse code with exact answers. Run `flatearth.exe --check ball` (and `shock`, `ironshock`, `shear`) to make the numbers first.
- `checks/eos.py` is the Tillotson equation for iron and olivine, values from Reinhardt & Stadel 2017, table A1.
- `checks/ball.py` measures the ball at the end from a `--dump`.

## Not in it

No spin, no water or air in the collapse, and the brighter and darker areas on the hot rock are drawn on. Cooling is sped up a lot, the real thing would take 1,000 to 3,000 years.

# Surface detail: asphalt and grass

The track and grass used to be flat colours from kerb to kerb and from the
circuit to the horizon. The lit shader in
[`renderer3d.hpp`](../include/apex3d/renderer3d.hpp) now generates detail for
both from value noise, with no image textures. It builds on the
[realistic lighting](realistic-lighting.md) pass.

## Before and after

| View | Before | After |
| --- | --- | --- |
| Chase (wide) | ![Before](evidence/apex3d-surface-before-wide.png) | ![After](evidence/apex3d-surface-after-wide.png) |
| TV | ![Before](evidence/apex3d-surface-before-tv.png) | ![After](evidence/apex3d-surface-after-tv.png) |

The pit lane gets its own rubbered band, centred where cars drive through it:

![Pit lane during the lap 37 stop](evidence/apex3d-surface-pit-lane.png)

Captured with, for example,
`./build/Apex3D --camera chase --zoom 1.5 --heatmap off --screenshot-time 1300 wide.ppm`
and `--screenshot-time 3084` for the pit lane.

## How surfaces are told apart

Each [`Vertex`](../include/apex3d/scene3d.hpp) carries two extra floats:

- `surface`: 0 plain, 1 asphalt, 2 grass (`enum class Surface`);
- `across`: for asphalt, the signed offset in metres from the lane the cars
  drive in, + to the right of travel.

`asphaltStrip` builds the road and pit lane and records each corner's offset;
`markSurface` tags the terrain grass. Every other mesh keeps `surface` 0 and
renders exactly as before. The shader receives `surface` as a `flat` input and
`across` interpolated across the strip.

## Asphalt

- **Base:** weathered asphalt is a mid grey with an albedo of about 0.1,
  lighter than the fresh blue-black vertex colour, which leaves room for
  darker rubber.
- **Grain:** noise with features of about 10 cm, ±12%.
- **Wear and repairs:** three-octave noise with patches of about 3 m, ±11%.
- **Rubber:** two tyre tracks 0.8 m either side of the cars' lane (an F1 car's
  track is about 1.6 m), on a broader Gaussian band 1.7 m wide, made patchier
  along the lap by slow noise. It darkens the surface by up to 65%.

The replay draws cars 2.25 m beside the reconstructed line so the field does
not overlap (car 4 to the right, every other car to the left; see
[`race_field.hpp`](../include/apex3d/race_field.hpp)). The rubber follows the
left lane, where most of the field runs, so it sits under the cars on screen.
That offset is now one constant, `physical::fieldLane`, shared by the car
placement and the road. Where the road narrows, the lane is pulled in so the
car stays inside the edge lines (see [edge-line-clearance.md](edge-line-clearance.md)),
and the band follows it there too. In the pit lane, where cars run on its centre line,
the band is centred on the lane.

## Grass

- **Lush and dry patches:** noise with features of about 50 m shifts the hue
  towards yellow-green or deep green rather than changing brightness.
- **Clumps and blades:** about 4 m and 30 cm, ±10% and ±8%.
- **Mowing stripes:** 6 m bands. Mown blades lean one way, so a band looks
  lighter from one side and darker from the other; the stripe's sign follows
  the view direction, as it does on a real lawn. They fade out beyond 700 m.

## Avoiding shimmer and seams

`keep(size, footprint)` fades each feature out once one pixel covers about half
of it, using `fwidth` of the world position as the metres-per-pixel footprint.
The grass patches also fade between 1.5 and 4 km. Every term averages to the
plain colour, so distant ground matches the sky pass's analytic ground without
a seam.

## Compared with photographs

Against broadcast footage of Monza the grey asphalt, dark racing line and
patchy grass are now close. Still short of a photograph:

- Rubber does not vary with braking zones or corner apexes; it follows the
  replay's lane, which is a depiction rather than a measured racing line.
- Asphalt has no specular sheen or wetness, and the white lines and kerbs are
  still flat colours.
- Grass has no blades or height near the camera, and Monza's park trees are
  still low-polygon shapes.

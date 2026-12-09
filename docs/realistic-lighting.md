# Realistic lighting: haze, sky fill light, tone mapping and anti-aliasing

Four shader changes move the 3D scene from a flat, game-like look towards a
broadcast picture. All of them are GLSL written for this project in
[`atmosphere_shader.hpp`](../include/apex3d/atmosphere_shader.hpp), shared by
the lit-mesh shader in [`renderer3d.hpp`](../include/apex3d/renderer3d.hpp) and
the sky pass in [`sky_shader.hpp`](../include/apex3d/sky_shader.hpp). No
library was added.

## Before and after

| View | Before | After |
| --- | --- | --- |
| Chase | ![Chase before](evidence/apex3d-lighting-before-chase.png) | ![Chase after](evidence/apex3d-lighting-after-chase.png) |
| TV | ![TV before](evidence/apex3d-lighting-before-tv.png) | ![TV after](evidence/apex3d-lighting-after-tv.png) |
| Overview | ![Overview before](evidence/apex3d-lighting-before-overview.png) | ![Overview after](evidence/apex3d-lighting-after-overview.png) |

All captures are lap 16 at race time 1300 s with the heatmap off, for example:

```bash
./build/Apex3D --camera tv --heatmap off --screenshot-time 1300 tv.ppm
```

## 1. Aerial perspective (distance haze)

Air scatters light out of every view ray and scatters sky light into it, in
proportion to how much air the ray crosses. Each surface colour is blended
towards a haze colour by

```text
haze = 1 - exp(-(d - 40 m) * meanDensity / 11 000 m)
```

At ground level that is about 9% at 1 km and 25% at 3 km, a clear summer day
in the Po valley. The haze used to start 6 km away, so it never appeared at
trackside distances; now distant trees, fences and hills soften and lose
saturation as they would in a photograph.

Haze density falls with height as `exp(-h / 600 m)`. `meanDensity` is that
density averaged along the straight ray between the camera's height and the
surface's height above the ground under the camera. A chase or TV camera a few
metres up sees the full haze, while the overview camera, hundreds of metres up
and looking down, crosses much thinner air and the circuit stays readable.

The haze colour is the horizon sky colour, brightened and warmed towards the
sun (forward scattering, `pow(cos θ, 6)`). The sky pass draws the ground beyond
the meshes with the same function, so the two still meet without a seam.

## 2. Hemispheric fill light

The old shader added one flat grey ambient term (`0.38`) to every surface,
whichever way it faced, which made undersides and canopies look flat and
objects float on the grass. Ambient light now blends between two colours by
the surface normal:

- facing up: sky light, about the old 0.38 with a slight blue cast;
- facing down: a dim green bounce from the grass.

Walls also lose up to 45% of their ambient light over the first 1.2 m above
the ground, where barriers, tyres and tree trunks see less open sky. The
height comes free from the terrain lift: meshes are built relative to the
ground, so the vertex `position.y` is already height above the terrain.

## 3. Filmic tone mapping

Lighting is computed in linear light, then mapped to the screen with
Narkowicz's fit of the ACES filmic curve at an exposure of 0.95, followed by
gamma 2.2. Highlights roll off smoothly instead of clipping, and contrast in
the midtones is closer to a camera. The exposure was chosen so near-camera
grass keeps its previous brightness (sampled pixels within a few levels of the
old capture). The dashboard and its colour keys are drawn by a separate shader
and are not tone mapped, and the heatmap colours still match the scale.

## 4. Anti-aliasing

The window already requested four-sample MSAA. Start-up now enables
`GL_MULTISAMPLE` explicitly and logs the sample count the driver granted, for
example `Anti-aliasing: 4x MSAA` on an Apple M4, so a missing multisample
buffer is visible in the console rather than as jagged edges.

## Limits

- The haze is a single-scattering approximation with fixed constants, not a
  model of the recorded humidity.
- The ambient term is a two-colour hemisphere, not image-based lighting, and
  the near-ground occlusion depends only on height, not on nearby geometry.
- The tone curve is applied per channel, so very bright saturated colours
  shift slightly in hue.

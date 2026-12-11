# Edge line clearance

The replay draws cars beside the reconstructed line so the field does not
overlap: `physical::fieldLane` (2.25 m) to the left or right. The measured
line is the racing line, so at apexes and on parts of the straights it runs
close to one edge of the road. There a fixed 2.25 m offset put a car's wheels
on the white edge line or over the grass (issue #51).

## The rule

[`track_edges.hpp`](../include/apex3d/track_edges.hpp) turns the measured
edges into lane limits: how far a car's centre may sit from the line with the
whole car inside the painted lines.

```
limit = edge - edge line (0.15 m) - half the car (1.0 m) - gap (0.10 m)
```

`cp3::clampLane(progress, lane)` keeps any lateral offset inside those limits.
The usable width never drops below a car's width (the narrowest point leaves
0.2 m of limit on one side), so the clamp always has a valid answer.

## Where it applies

- The two-car replay (`race_field.hpp`) and the full field
  (`field_simulation.hpp`) clamp each car's preferred lane at its progress.
- The post-race in-lap (`post_race.hpp`) does the same.
- The traffic replay (`traffic_replay.hpp`) aims lane changes only at clamped
  lanes, pulls any carried-over offset back inside the lines, and its overlap
  solver now searches in line coordinates: it queues a car along the line or
  moves it sideways only within the limits. Before, it allowed up to 4.7 m
  either side regardless of the road.
- The rubbered band on the asphalt follows the clamped left lane, so it still
  sits under the cars.

Cars in the pit lane and during the post-race return keep their own paths.

## Verification

`race_safety` measures, over 67,662 snapshots of the whole race, the gap
between each racing car's wheels and the nearer edge line. The least gap is
0.07 m (never on the line), with no body overlaps; the largest spacing
adjustment rose from 5.1 m to 6.4 m because cars can no longer use the
grass to pass. The leader and the two-car replay are checked every 0.25 s.

Lap 17, start-finish straight towards the first chicane, before and after:

![Before: left wheels on the edge line](evidence/apex3d-edge-clearance-before-chase.png)
![After: inside the line, over the rubbered band](evidence/apex3d-edge-clearance-after-chase.png)

## Limits

The lanes remain a depiction, not measured racing lines. Where the road is
narrow, two cars side by side now run closer together than 2.25 m apart.

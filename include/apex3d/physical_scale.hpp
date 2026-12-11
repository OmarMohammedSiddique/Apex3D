#pragma once

#include "cp3_scene.hpp"
#include "generated/monza_2025.hpp"

namespace apex3d::physical {
// The CP2 curves retain their teaching coordinates. Only the 3D boundary
// converts them to metres; one canonical scale applies to every object.
inline double metresPerSceneUnit() {
    static const double scale = cp3::circuitMetres / cp3::makePath().back().distance;
    return scale;
}
inline double sceneUnits(double metres) { return metres / metresPerSceneUnit(); }
inline constexpr double trackWidth = 12.0; // nominal, for scenery clearance checks; the road uses measured edges (track_edges.hpp)
inline constexpr double roadHeight = 0.10;
inline constexpr double kerbWidth = 0.80;
inline constexpr double kerbHeight = 0.16;
inline constexpr double carWidth = 2.0;
inline constexpr double wheelbase = 3.6; // 2025 maximum, representative model
inline constexpr double tyreRadius = 0.360;
inline constexpr double frontTyreWidth = 0.305;
inline constexpr double rearTyreWidth = 0.405;
inline constexpr double rimRadius = 18.0 * 0.0254 / 2.0;
inline constexpr double pitWidth = 4.0;
// The replay draws cars this far beside the reconstructed line so the field does
// not overlap: car 4 to the right, every other car to the left (race_field.hpp).
// Where the road is narrow the lane is pulled in so the car stays inside the edge
// lines (cp3::clampLane). The rubbered band on the asphalt follows the left lane.
inline constexpr double fieldLane = 2.25;
inline constexpr double edgeLineWidth = 0.15; // painted white line inside each measured edge
inline constexpr double edgeLineGap = 0.10;   // smallest gap between a car's wheels and the line
inline constexpr double pitBayOffset = 3.5;
inline constexpr double garageHeight = 6.0;
inline constexpr double crewHeight = 1.15; // crouched service posture
} // namespace apex3d::physical

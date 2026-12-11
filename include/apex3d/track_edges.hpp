#pragma once
// Measured track width. The edges of the paved surface come from Regione Lombardia's
// topographic survey (DBGT, CC BY 4.0); tools/track_surface.py measures them from the
// measured line every 5 m, leaving out asphalt run-off and the pit lane. The road is
// therefore not symmetric about the line: the cars' line runs close to an edge where
// the racing line uses the full width.
#include "generated/monza_track_2025.hpp"
#include "physical_scale.hpp"
#include <algorithm>
#include <cmath>
namespace apex3d::cp3 {
struct TrackEdges { double left,right; }; // metres from the measured line
inline TrackEdges trackEdges(double progress){
    constexpr int count=static_cast<int>(measuredTrackEdgeLeft.size());
    if(!std::isfinite(progress))progress=0;
    const double k=(progress-std::floor(progress))*count;
    const int i=std::clamp(static_cast<int>(k),0,count-1),j=(i+1)%count;const double t=k-i;
    return {measuredTrackEdgeLeft[i]*(1-t)+measuredTrackEdgeLeft[j]*t,measuredTrackEdgeRight[i]*(1-t)+measuredTrackEdgeRight[j]*t};
}
// How far a car's centre may sit from the measured line, in metres, with the whole car
// (wheels included) inside the painted edge lines and a small gap to them.
struct LaneLimits { double left,right; }; // left: largest offset to the left; right: to the right
inline LaneLimits laneLimits(double progress){
    constexpr double inset=physical::edgeLineWidth+physical::carWidth/2+physical::edgeLineGap;
    const auto e=trackEdges(progress);return {e.left-inset,e.right-inset};
}
// Clamp a lateral offset (+ to the left of travel) into the lane limits.
inline double clampLane(double progress,double lane){
    const auto l=laneLimits(progress);
    if(l.left<-l.right)return (l.left-l.right)/2; // narrower than a car: keep it centred
    return std::clamp(lane,-l.right,l.left);
}
} // namespace apex3d::cp3

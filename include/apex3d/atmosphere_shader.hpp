#pragma once
// GLSL shared by the lit-mesh and sky fragment shaders. Both passes must fade
// to the same haze and pass through the same tone curve, or the analytic far
// ground in the sky pass would show a seam where the terrain mesh ends.
// program() in renderer3d.hpp inserts this after the #version line.
namespace apex3d::three {
inline constexpr char atmosphereGlsl[] = R"(
// Value noise in [0,1] with mean 0.5: a hashed value at each lattice point,
// blended with a smoothstep. Used for clouds and for surface detail.
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
// Horizon haze colour in linear light (display value .83,.88,.90).
const vec3 horizonLinear=vec3(0.663,0.755,0.793);
// Aerial perspective: light is scattered out of, and haze in to, each view ray
// in proportion to the haze it crosses. At ground level a 1/e distance of
// 11 km gives roughly 9% haze at 1 km and 25% at 3 km, a clear summer day in
// the Po valley. Haze density falls as exp(-h/600 m), so a ray from a high
// overview camera looking down crosses far less of it than one along the ground.
// Heights are metres above the ground under the camera.
float hazeAmount(float distanceMetres,float eyeHeight,float pointHeight){
    const float scaleHeight=600.0;
    float a=max(eyeHeight,0.0)/scaleHeight,b=max(pointHeight,0.0)/scaleHeight;
    // Mean of exp(-h/H) along the straight ray between the two heights.
    float meanDensity=abs(a-b)<0.001?exp(-a):(exp(-b)-exp(-a))/(a-b);
    return 1.0-exp(-max(distanceMetres-40.0,0.0)*meanDensity/11000.0);
}
// Haze towards the sun is brighter and warmer (forward scattering).
vec3 hazeColour(vec3 ray,vec3 sun,vec3 sunTint){
    float forward=pow(max(dot(ray,sun),0.0),6.0);
    return horizonLinear+vec3(0.30,0.22,0.10)*sunTint*forward;
}
// Hemispheric ambient: sky light from above, light bounced off the grass from
// below. Upward faces get about the previous flat 0.38, slightly blue; faces
// turned down get a dim green bounce, so undersides and overhangs read darker.
vec3 hemisphereAmbient(vec3 n){
    const vec3 skyLight=vec3(0.33,0.36,0.41);
    const vec3 groundBounce=vec3(0.12,0.14,0.09);
    return mix(groundBounce,skyLight,n.y*0.5+0.5);
}
// Filmic tone curve (Narkowicz's ACES fit) with exposure, then sRGB-style gamma.
// The exposure is set so midtones keep their previous brightness while
// highlights roll off instead of clipping.
vec3 toneMap(vec3 linearColour){
    const float exposure=0.95;
    vec3 x=max(linearColour*exposure,vec3(0.0));
    vec3 mapped=clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0);
    return pow(mapped,vec3(1.0/2.2));
}
)";
} // namespace apex3d::three

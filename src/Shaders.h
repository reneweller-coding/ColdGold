/**
 * @file Shaders.h
 * @brief The GLSL 330 programs: the lit scenery (snow, markings, the jumper's shadow, fog), the skinned jumper and
 *        the sky.
 * @author Rene Weller
 */
#pragma once

namespace coldgold
{

/**
 * @brief Vertex stage of the scenery: the crowd may bounce (mode 2), the trees sway (mode 10). A forest's near trees
 *        are drawn as instances (instanced 1: instanceTransform places each), its far trees as pictures that turn to
 *        face the view; between treeBand's distances the one look hands over to the other.
 */
inline const char *LitVs = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec2 vertexTexCoord2;
layout( location = 10 ) in mat4 instanceTransform;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform int mode;
uniform int instanced;    // 1: drawn as instances (mvp then is the view and projection only)
uniform float time;
uniform vec3 treeSway;
uniform vec4 treeEye;     // the camera the forest's looks are picked for
uniform vec4 treeView;    // where the far pictures face: a point (w 1) or a direction (w 0, the sun)
uniform vec2 treeBand;    // near trees hand over to their pictures between these distances (m)
uniform vec4 clipPlane;   // the mirror pass cuts away what lies below the ice
out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
out vec2 fragUv;
out vec2 fragUv2;
out vec3 objPos;
flat out vec4 fanA;   // the crowd's looks (CrowdShaders.h); nothing here
flat out vec4 fanB;
#ifdef TREES
uniform int  floodCount;      // the floodlights (LitFs, floodPools())
uniform vec4 floodAt[12];
uniform vec4 floodAxis[12];
out vec4 treePool;
#endif
void main()
{
    vec3 p = vertexPosition;
    vec3 nrm = vertexNormal;
    mat4 model = instanced == 1 ? instanceTransform : matModel;
    fanA = fanB = vec4( 0.0 );
    fragUv2 = vertexTexCoord2;
    vec3 sway = vec3( 0.0 );
    if ( mode == 10 )
    {
        // What the vertex is, by its colour's alpha: plain (1), a branch card (0.75), a far picture (0.25), textured
        // the same from both sides (0.62: the trunk, the top's cards). A forest's mesh holds only the far pictures;
        // its near trees are instances. The fragment stage gets (how far the hand-over is, the kind) in fragUv2.
        float a = vertexColor.a;
        float kind = a > 0.9 ? 0.0 : a > 0.7 ? 1.0 : a > 0.5 ? 3.0 : 2.0;
        vec3 foot = vec3( p.x - vertexTexCoord2.x, p.y - vertexTexCoord2.y, p.z );
        float up = max( vertexTexCoord2.y, 0.0 );
        float lod = 0.0;
        if ( instanced == 1 )
        {
            foot = instanceTransform[3].xyz;
            up = max( ( model * vec4( p, 1.0 ) ).y - foot.y, 0.0 );
            lod = smoothstep( treeBand.x, treeBand.y, distance( foot, treeEye.xyz ) );
        }
        else if ( kind == 2.0 )
        {
            // A far picture stands on the trunk's line: turned about it to face the view (vertexNormal.x is how
            // far the corner lies to the side), its normal leaning out to that side like a cone's. Nearer than the
            // hand-over begins it shrinks to nothing (the near tree is there).
            foot = vec3( p.x, p.y - vertexTexCoord2.y, p.z );
            vec3 to = treeView.w > 0.5 ? treeView.xyz - foot : treeView.xyz;
            vec2 d = normalize( to.xz + vec2( 1e-4, 0.0 ) );
            vec2 right = vec2( d.y, -d.x );
            float s = vertexNormal.x;
            p.xz += right * s;
            vec2 lean = right * sign( s ) * 0.55 + d * 0.45;
            nrm = normalize( vec3( lean.x, 0.6, lean.y ) );
            lod = smoothstep( treeBand.x, treeBand.y, distance( foot, treeEye.xyz ) );
            if ( lod <= 0.0 ) p = foot;
        }
        fragUv2 = vec2( lod, kind );
        // A tree in the wind: the higher up, the more it gives; leaning downwind in the gusts that roll over the
        // forest, swinging back and forth on its own beat. In a storm (above 1) the gusts roll through quicker and
        // the crowns whip faster.
        float bend = up * up * 0.0028 * treeSway.z;
        float storm = max( treeSway.z - 1.0, 0.0 );
        float phase = foot.x * 0.13 + foot.z * 0.04;
        float gust = 0.5 + 0.5 * sin( time * ( 0.23 + 0.5 * storm ) - ( foot.x * treeSway.x + foot.z * treeSway.y ) * 0.012 );
        float beat = time * ( 1.0 + 0.6 * storm );
        float swing = sin( beat * 1.5 + phase ) * 0.65 + sin( beat * 0.61 + phase * 1.7 ) * 0.35;
        sway.xz = treeSway.xy * bend * ( 0.25 + 0.75 * gust ) * ( 0.55 + 0.45 * swing );
        sway.y = -bend * 0.08;
        if ( instanced == 0 ) p += sway;
    }
    vec4 wp = model * vec4( p, 1.0 );
    if ( instanced == 1 ) wp.xyz += sway;
    gl_ClipDistance[0] = dot( vec4( wp.xyz, 1.0 ), clipPlane );
    fragPos = wp.xyz;
#ifdef TREES
    treePool = vec4( 0.0 );
    for ( int i = 0; i < floodCount; ++i )
    {
        vec3  to = floodAt[i].xyz - wp.xyz;
        float d2 = dot( to, to ), c = max( dot( to, floodAxis[i].xyz ), 1e-3 ), c2 = c * c;
        float light = exp( ( c2 - d2 ) * floodAt[i].w / c2 ) * min( floodAxis[i].w / d2, 2.0 );
        treePool += vec4( to * inversesqrt( d2 ), 1.0 ) * light;
    }
#endif
    objPos = vertexPosition;
    fragNormal = normalize( mat3( instanced == 1 ? instanceTransform : matNormal ) * nrm );
    fragColor = vertexColor;
    fragUv = vertexTexCoord;
    gl_Position = instanced == 1 ? mvp * wp : mvp * vec4( p, 1.0 );
}
)";

/** @brief Vertex stage of the jumper: skinned by the bones. */
inline const char *SkinVs = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec4 vertexBoneIds;
in vec4 vertexBoneWeights;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 boneMatrices[128];
uniform vec4 clipPlane;
out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
out vec2 fragUv;
out vec2 fragUv2;
out vec3 objPos;
flat out vec4 fanA;
flat out vec4 fanB;
void main()
{
    fragUv2 = vec2( 0.0 );
    fanA = fanB = vec4( 0.0 );
    mat4 skin = boneMatrices[int( vertexBoneIds.x )] * vertexBoneWeights.x +
                boneMatrices[int( vertexBoneIds.y )] * vertexBoneWeights.y +
                boneMatrices[int( vertexBoneIds.z )] * vertexBoneWeights.z +
                boneMatrices[int( vertexBoneIds.w )] * vertexBoneWeights.w;
    vec4 pos = skin * vec4( vertexPosition, 1.0 );
    vec3 nrm = normalize( mat3( skin ) * vertexNormal );
    objPos = vertexPosition;
    fragPos = vec3( matModel * pos );
    gl_ClipDistance[0] = dot( vec4( fragPos, 1.0 ), clipPlane );
    fragNormal = normalize( mat3( matNormal ) * nrm );
    fragColor = vec4( 1.0 );
    fragUv = vertexTexCoord;
    gl_Position = mvp * pos;
}
)";

/**
 * @brief Fragment stage of everything lit.
 *
 * mode 0 plain, 1 the landing hill (texture coordinates: distance, lateral -1..1; the lines are drawn here), 3
 * snow-covered terrain, 4 the jumper's body (its suit coloured by the rest pose's position), 11 a spectator's body and
 * 12 a far spectator's picture (Crowd.h); the rest as SurfaceE says.
 * Compiled once more with TREES for the forests: only that program cuts the trees' cards out (a program that may throw
 * pixels away loses the depth test ahead of its shading, so the rest of the scene does without).
 */
inline const char *LitFs = R"(
#version 330
#extension GL_ARB_texture_gather : enable
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
in vec2 fragUv;
in vec2 fragUv2;
in vec3 objPos;
#ifdef TREES
in vec4 treePool;             // TREE: the floodlights that reach it, each a direction as long as it is bright (w: their sum)
#endif
flat in vec4 fanA;            // FAN, IMPOSTOR: jacket, stripe, trousers, hat as 0xRRGGBB
flat in vec4 fanB;            // ... skin, the style's bits, the part (FAN), the dither between levels
uniform sampler2D texture0;
uniform sampler2D texture1;   // BODY: the start number's bib (SuitDecal.cpp), when colDiffuse.g is off; FAN: the flags
uniform sampler2D texture2;   // BODY: the snow on the suit, when colDiffuse.b is off
uniform sampler2D texture3;   // IMPOSTOR: the flags
uniform int fanBake;          // FAN: the far pictures being painted (Crowd.h): 1 masks, 2 normal and more, 3 bands
uniform float fanShade;       // IMPOSTOR: the light the bodies' occlusion takes, given back as shade (1: none)
uniform vec4 colDiffuse;
uniform int mode;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform vec3 camPos;
uniform vec3 shadowPos;
uniform vec3 shadowAxis;
uniform vec3 shadowSize;
uniform vec4 marks;
uniform vec3 goalColor;
uniform vec3 suitA;
uniform vec3 suitB;
uniform vec3 suitC;
uniform vec3 suitD;      // BODY, HELMET: the design's accent
uniform int suitStyle;   // BODY, HELMET: the design (0 the players' layouts, 1 .. 12 the nations', Nations.cpp)
uniform float kneeY;     // BODY: the body's knee joint above its soles (m; SkinModel::kneeHeight())
uniform float night;
uniform vec4 lampZone;
uniform float lampLevel;
uniform int  floodCount;       // night: the floodlights near the view (Renderer::setFloods())
uniform vec4 floodAt[12];      // ... their heads (w: how fast the light fades beside its middle)
uniform vec4 floodAxis[12];    // ... the way back to the head from where its middle meets the ground (w: its squared length)
uniform vec4 floodFrom;        // ... the middle of the pools that are drawn, w how far they reach
uniform int  floodBodies;      // ... the figures that stand in their light
uniform vec4 floodLow[5];      // ... from the feet (w: how thick)
uniform vec4 floodHigh[5];     // ... to the head
uniform float snowExposure;
uniform sampler2D shadowMap;
uniform mat4 lightVP;
uniform float shadowOn;
uniform float shadowTexel;
uniform sampler2D shadowMapFar;   // the wide cascade
uniform mat4 lightVPFar;
uniform vec4 shadowFar;           // on, its texel, the push along the normal (m)
uniform vec3 cloudShadow;
uniform vec4 fogBank;
uniform sampler2D mirrorTex;   // the mirrored scene (Renderer::reflectionPass())
uniform vec4 mirrorOn;         // on, the frame's pixel (1/width, 1/height), the mirror's pixel in frame pixels
uniform vec4 mirrorPlane;      // the mirror's plane: normal, minus its distance
uniform float iceGloss;        // Renderer::setIce()
uniform float snowWear;        // Renderer::setSnowWear(): how much the piste has been skied on (0 fresh .. 1)
uniform float snowBuilt;    // 1: a ramp and a city's floor: no needles, no rock, little wind
uniform float snowStreaks;     // Renderer::setSnowStreaks(): the piste's near-field tracks (0 none .. 1)
uniform vec4 moonLight;        // towards the moon, its light (0 none)
uniform float alpenglow;       // the low sun's pink on the far snow (0 none .. 1)
uniform float treeBake;        // 1: baking the trees' far pictures (their colour, unlit)
uniform float treeCover;       // 1: the trees' edges as coverage (multisampled: alpha to coverage), 0: cut out
uniform vec4 spindrift;        // a storm's snow over the ground: the wind's way (x, z), how far it has blown, how much
uniform float sunShade;        // how dark the shadow map's shadows are (1; a weak sun behind cloud casts faint ones)
uniform sampler2DArray detailTex;   // the surfaces' fine detail (Renderer::loadDetail()): snow, groomed snow, ice,
                                    // wood, rock, painted metal, concrete, wind-blown snow, a worn piste; rg the
                                    // normal's slope, b the brightness, a the last two's crust and ice
uniform float detailOn;        // 0 none (low), 1 one look along the surface's main axis (medium), 2 three (high)
uniform sampler2D boardTex;    // the boards, banners and flags (Boards.h)
uniform sampler2D noiseTex;    // random numbers, one a texel (Renderer::loadNoise()): noise()

// One bilinear look into a shadow map: the four texels round the point compared, their results blended.
float shadowTap( sampler2D map, float texel, vec2 uv, float z )
{
    vec2 t = uv / texel - 0.5;
    vec2 f = fract( t );
#ifdef GL_ARB_texture_gather
    // All four in one look (its corners from the lower left on: w, z, x, y).
    vec4 s = step( vec4( z ), textureGather( map, ( floor( t ) + 1.0 ) * texel ) );
    return mix( mix( s.w, s.z, f.x ), mix( s.x, s.y, f.x ), f.y );
#else
    vec2 b = ( floor( t ) + 0.5 ) * texel;
    float s00 = z > texture( map, b ).r ? 0.0 : 1.0;
    float s10 = z > texture( map, b + vec2( texel, 0.0 ) ).r ? 0.0 : 1.0;
    float s01 = z > texture( map, b + vec2( 0.0, texel ) ).r ? 0.0 : 1.0;
    float s11 = z > texture( map, b + vec2( texel ) ).r ? 0.0 : 1.0;
    return mix( mix( s00, s10, f.x ), mix( s01, s11, f.x ), f.y );
#endif
}
out vec4 finalColor;

float hash( vec2 p )
{
    return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 );
}

// Smooth noise, a random number at every whole place: they lie in a texture (it repeats every 256), whose filter blends the
// four round the point, instead of four sines a call (the snow calls it some twenty times a pixel).
float noise( vec2 p )
{
    vec2 f = fract( p );
    return textureLod( noiseTex, ( floor( p ) + f * f * ( 3.0 - 2.0 * f ) + 0.5 ) / 256.0, 0.0 ).r;
}

// A colour packed as 0xRRGGBB into a float (the crowd's looks; exact, flat: no rounding up, above 2^23 a float's step
// is a whole 1).
vec3 unpackRgb( float v )
{
    float x = min( floor( v + 0.25 ), 16777215.0 );
    return vec3( floor( x / 65536.0 ), mod( floor( x / 256.0 ), 256.0 ), mod( x, 256.0 ) ) / 255.0;
}

// The screen door between two levels of the crowd: a spectator changing level is drawn in both, each through its
// half of a 4x4 ordered pattern (d 0 .. 1: where the pattern lies above d; below 0: where it lies below -d).
bool fanHidden( float d )
{
    const float bayer[16] = float[16]( 0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0 );
    ivec2 q = ivec2( mod( gl_FragCoord.xy, 4.0 ) );
    float b = ( bayer[q.x + q.y * 4] + 0.5 ) / 16.0;
    return d >= 0.0 ? b < d : b >= -d;
}

// A unit vector in two numbers 0 .. 1 (octahedral), and back.
vec2 octEncode( vec3 n )
{
    n /= abs( n.x ) + abs( n.y ) + abs( n.z );
    vec2 e = n.z >= 0.0 ? n.xy : ( 1.0 - abs( n.yx ) ) * vec2( n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0 );
    return e * 0.5 + 0.5;
}
vec3 octDecode( vec2 e )
{
    e = e * 2.0 - 1.0;
    vec3 n = vec3( e, 1.0 - abs( e.x ) - abs( e.y ) );
    if ( n.z < 0.0 ) n.xy = ( 1.0 - abs( n.yx ) ) * vec2( n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0 );
    return normalize( n );
}

// Coverage of a line across the hill at distance 'at' with half width 'w' (anti-aliased).
float line( float d, float at, float w )
{
    float fw = max( fwidth( d ), 1e-4 );
    // Seen from afar or at a grazing angle the line fades rather than smearing into a broad band.
    return ( 1.0 - smoothstep( w - fw, w + fw, abs( d - at ) ) ) * clamp( 2.0 * w / ( w + fw ), 0.0, 1.0 );
}

// Coverage of lines every 'step' metres.
float lines( float d, float step, float w )
{
    float m = abs( fract( d / step + 0.5 ) - 0.5 ) * step;
    float fw = max( fwidth( d ), 1e-4 );
    return ( 1.0 - smoothstep( w - fw, w + fw, m ) ) * clamp( 2.0 * w / ( w + fw ), 0.0, 1.0 );
}

// Glossy ice: a sharp glint of the sun (bright enough to bloom) and what the ice mirrors, the more the flatter the
// view (Fresnel): the sky from the haze at the horizon to its own blue above and, at night, the floodlights' warm
// light; where the frame has a mirror image of the scene (mirrorOn) and this surface lies in its plane, that image
// instead, a little blurred and wobbling with the roughness (the curling sheet's pebbles): athletes, stones, lamps.
vec3 iceShine( vec3 col, vec3 n, float sh, float rough )
{
    vec3  v = normalize( camPos - fragPos );
    vec3  hv = normalize( v + sunDir );
    float spec = pow( max( dot( n, hv ), 0.0 ), 140.0 );
    float fres = pow( 1.0 - max( dot( n, v ), 0.0 ), 4.0 ) * 0.6;
    vec3  rv = reflect( -v, n );
    vec3  sky = mix( fogColor, skyAmbient * 1.15, clamp( rv.y * 2.0, 0.0, 1.0 ) );
    vec3  shine = col + sunColor * spec * 2.2 * sh + mix( sky, vec3( 1.0, 0.92, 0.75 ) * lampLevel, night * 0.6 ) * fres;
    if ( mirrorOn.x < 0.5 ) return shine;
    // The plane is tested from the side the ice is seen from (whichever way its faces are wound).
    vec3  nv = dot( n, v ) < 0.0 ? -n : n;
    float off = abs( dot( vec4( fragPos, 1.0 ), mirrorPlane ) );
    float planar = smoothstep( 0.90, 0.97, dot( nv, mirrorPlane.xyz ) ) * ( 1.0 - smoothstep( 0.04, 0.25, off ) );
    if ( planar <= 0.0 ) return shine;
    vec2 uv = gl_FragCoord.xy * mirrorOn.yz;
    uv += ( vec2( noise( fragPos.xz * 3.1 ), noise( fragPos.zx * 3.1 + 7.3 ) ) - 0.5 ) * rough * 0.006;
    // Blurred over a few of the mirror's pixels (more on the rough sheet), more along the view's depth.
    vec2 o = mirrorOn.yz * mirrorOn.w * ( 0.6 + 1.4 * rough );
    vec3 m = texture( mirrorTex, uv ).rgb * 0.2;
    for ( int k = 0; k < 8; ++k )
    {
        float a = float( k ) * 0.7854;
        m += texture( mirrorTex, uv + vec2( cos( a ), sin( a ) * 1.6 ) * o * ( k % 2 == 0 ? 1.0 : 0.6 ) ).rgb * 0.1;
    }
    // The image takes the sky's place (not the floodlights' sheen) as strongly as ice mirrors (Fresnel, seen from
    // the right side): what is darker than the sky, an athlete, a stone, shows as a darker reflection.
    float f = ( 0.03 + 0.97 * pow( 1.0 - max( dot( nv, v ), 0.0 ), 5.0 ) ) * 0.85;
    return mix( shine, max( shine + ( m - sky * ( 1.0 - 0.6 * night ) ) * f, vec3( 0.0 ) ), planar );
}

// The fine detail of a material, a tile of detailTex laid on from the world's axes (triplanar on high, the surface's
// main axis on medium), 'scale' metres a tile: it bends the normal a little (bump) and returns the brightness (about 1,
// 'amount' up or down), both fading out with the distance (fade). dpx, dpy: the position's change to the next pixel
// (taken outside any branch: the looks may lie in one).
float detail( float layer, float scale, float bump, float amount, float fade, vec3 dpx, vec3 dpy, inout vec3 n )
{
    vec3 p = fragPos / scale, gx = dpx / scale, gy = dpy / scale;
    vec3 w = abs( n );
    vec4 t;
    vec3 bend;
    if ( detailOn > 1.5 )
    {
        w = w * w * w * w;
        w /= w.x + w.y + w.z;
        vec4 tx = textureGrad( detailTex, vec3( p.zy, layer ), gx.zy, gy.zy );
        vec4 ty = textureGrad( detailTex, vec3( p.xz, layer ), gx.xz, gy.xz );
        vec4 tz = textureGrad( detailTex, vec3( p.xy, layer ), gx.xy, gy.xy );
        t = tx * w.x + ty * w.y + tz * w.z;
        vec2 sx = tx.rg * 2.0 - 1.0, sy = ty.rg * 2.0 - 1.0, sz = tz.rg * 2.0 - 1.0;
        bend = vec3( 0.0, sx.y, sx.x ) * w.x + vec3( sy.x, 0.0, sy.y ) * w.y + vec3( sz.x, sz.y, 0.0 ) * w.z;
    }
    else
    {
        bool top = w.y >= max( w.x, w.z ), side = !top && w.x >= w.z;
        vec2 uv = top ? p.xz : side ? p.zy : p.xy;
        vec2 ux = top ? gx.xz : side ? gx.zy : gx.xy, uy = top ? gy.xz : side ? gy.zy : gy.xy;
        t = textureGrad( detailTex, vec3( uv, layer ), ux, uy );
        vec2 s = t.rg * 2.0 - 1.0;
        bend = top ? vec3( s.x, 0.0, s.y ) : side ? vec3( 0.0, s.y, s.x ) : vec3( s.x, s.y, 0.0 );
    }
    n = normalize( n + bend * bump * fade );
    return 1.0 + ( t.b - 0.5 ) * 2.0 * amount * fade;
}

// The same along a surface's own coordinates (a piste's uv: along, across in metres), the bend in the world's x and z.
float detailUv( float layer, vec2 uv, float scale, float bump, float amount, float fade, inout vec3 n )
{
    vec4 t = texture( detailTex, vec3( uv / scale, layer ) );
    vec2 s = t.rg * 2.0 - 1.0;
    n = normalize( n + vec3( s.y, 0.0, s.x ) * bump * fade );
    return 1.0 + ( t.b - 0.5 ) * 2.0 * amount * fade;
}

// The snow between its grain and the hill's shape, as the wind has left it: ripples and small drifts (the wind along x),
// at two sizes turned against each other (so no tile shows), stronger and weaker from place to place. How strong it is
// bends the normal; returned: x the brightness (hollows darker), y the crust the wind has polished (0 .. 1), z the
// place's own (0 .. 1, some hundred metres wide).
vec3 windSnow( float strength, inout vec3 n )
{
    vec2 p = fragPos.xz;
    vec2 a = vec2( 0.940 * p.x + 0.342 * p.y, -0.342 * p.x + 0.940 * p.y );
    vec4 large = texture( detailTex, vec3( a / 31.0, 7.0 ) );
    vec4 small = texture( detailTex, vec3( vec2( 0.819 * p.x - 0.574 * p.y, 0.574 * p.x + 0.819 * p.y ) / 11.3, 7.0 ) );
    vec4 place = texture( detailTex, vec3( p.yx / 290.0 + 0.37, 7.0 ) );
    float here = strength * ( 0.55 + 0.9 * place.a );
    vec2 s1 = ( large.rg * 2.0 - 1.0 ) * 0.36, s2 = ( small.rg * 2.0 - 1.0 ) * 0.24;
    vec2 s = vec2( 0.940 * s1.x - 0.342 * s1.y, 0.342 * s1.x + 0.940 * s1.y ) +
             vec2( 0.819 * s2.x + 0.574 * s2.y, -0.574 * s2.x + 0.819 * s2.y );
    n = normalize( n + vec3( s.x, 0.0, s.y ) * here );
    float hollow = ( large.b - 0.5 ) * 0.13 + ( small.b - 0.5 ) * 0.08;
    return vec3( 1.0 + hollow * here, large.a, place.b );
}

// A piste as its skiers leave it: their tracks along it (uv: along, across; m), the edges thrown up, places scraped to
// the ice. Returned: x the brightness, y the ice (0 .. 1).
vec2 wornSnow( vec2 uv, float strength, vec3 along, vec3 across, inout vec3 n )
{
    vec4 t = texture( detailTex, vec3( uv.yx / vec2( 9.0, 13.0 ), 8.0 ) );
    vec4 u = texture( detailTex, vec3( vec2( uv.y + uv.x * 0.09, uv.x ) / vec2( 14.0, 23.0 ) + 0.41, 8.0 ) );
    vec2 s = ( t.rg * 2.0 - 1.0 ) * 0.30 + ( u.rg * 2.0 - 1.0 ) * 0.26;
    n = normalize( n + ( across * s.x + along * s.y ) * strength );
    return vec2( 1.0 + ( ( t.b - 0.5 ) * 0.34 + ( u.b - 0.5 ) * 0.26 ) * strength, smoothstep( 0.62, 0.86, u.a ) );
}

// What lies on snow nobody clears: needles, twigs and scales of bark, blown together in places. p: metres, much: how many;
// returned: how much of it covers the snow here, y its shade. It shows close by only (a grain of it is centimetres).
vec2 litter( vec2 p, float much, float dist )
{
    float seen = 1.0 - smoothstep( 14.0, 46.0, dist );
    if ( seen <= 0.0 || much <= 0.0 ) return vec2( 0.0 );
    float place = smoothstep( 0.50, 0.80, noise( p * 0.16 ) * 0.65 + noise( p * 0.71 + 5.0 ) * 0.35 ) * much;
    float cover = 0.0, tone = 0.0;
    for ( int k = 0; k < 2; ++k )
    {
        // Two sizes: short needles, and now and then a twig.
        float size = k == 0 ? 11.0 : 3.1;
        vec2  q = p * size + float( k ) * 17.3, cell = floor( q );
        float h = hash( cell );
        if ( h > place * ( k == 0 ? 0.75 : 0.35 ) ) continue;
        float a = hash( cell + 4.7 ) * 6.2832;
        vec2  d = fract( q ) - 0.5 - ( vec2( hash( cell + 1.3 ), hash( cell + 8.1 ) ) - 0.5 ) * 0.5;
        d = vec2( d.x * cos( a ) + d.y * sin( a ), d.y * cos( a ) - d.x * sin( a ) );
        float aa = max( fwidth( q.x ) + fwidth( q.y ), 1e-3 );
        float thick = k == 0 ? 0.045 : 0.03;
        float on = ( 1.0 - smoothstep( thick, thick + aa, abs( d.y + d.x * d.x * 0.5 ) ) ) * ( 1.0 - smoothstep( 0.22, 0.27, abs( d.x ) ) ) *
                   clamp( thick * 2.5 / aa, 0.0, 1.0 );
        if ( on > cover ) { cover = on; tone = h * 9.0; }
    }
    return vec2( cover * seen, fract( tone ) );
}

// The floodlights' pools at night: every mast lights its own round of the ground, bright in its middle and warm, dimmer and
// colder between two of them; each figure throws a faint shadow away from every lamp near it, as in a real arena.
// Returned: the tint, w the brightness (1: the floodlights' even light, which it becomes with the distance).
vec4 poolLight( float sum, float here )
{
    float lit = 0.58 + 0.62 * ( 1.0 - exp( -1.2 * sum ) );
    vec3  tint = mix( vec3( 0.96, 0.98, 1.05 ), vec3( 1.12, 1.03, 0.87 ), clamp( sum, 0.0, 1.0 ) );
    return mix( vec4( 1.0 ), vec4( tint, lit ), here );
}
vec4 floodPools( vec3 p, vec3 n, bool ground )
{
    float here = 1.0 - smoothstep( 0.55, 1.0, length( p.xz - floodFrom.xz ) / floodFrom.w );
#ifdef TREES
    // A tree's was summed at its vertices.
    return poolLight( 0.35 * treePool.w + 0.75 * max( dot( n, treePool.xyz ), 0.0 ), here );
#endif
    if ( here <= 0.0 ) return vec4( 1.0 );
    // Is a figure near enough to throw a shadow here?
    int who = 0;
    if ( ground )
        for ( int k = 0; k < floodBodies; ++k )
        {
            vec3 d = p - floodLow[k].xyz;
            if ( dot( d, d ) < 260.0 ) who |= 1 << k;
        }
    // (Written without a 'continue': measured on the Deck, the loop with one took most of the pools' time even when it
    // skipped every lamp; presumably the lamps are then looked up for each pixel on its own.)
    float sum = 0.0;
    for ( int i = 0; i < floodCount; ++i )
    {
        vec3  to = floodAt[i].xyz - p;
        float d2 = dot( to, to ), c = max( dot( to, floodAxis[i].xyz ), 0.0 ), c2 = c * c;
        float off = ( d2 - c2 ) * floodAt[i].w;
        if ( off < 5.3 * c2 && c2 > 0.04 * d2 )
        {
            float light = exp( -off / c2 ) * min( floodAxis[i].w / d2, 2.0 );
            to *= inversesqrt( d2 );
            light *= 0.35 + 0.75 * max( dot( n, to ), 0.0 );
            for ( int k = 0; k < floodBodies; ++k )
            {
                if ( ( who & ( 1 << k ) ) != 0 )
                {
                    // How near the way to the lamp passes the line from the feet to the head.
                    vec3  v = floodHigh[k].xyz - floodLow[k].xyz, w = p - floodLow[k].xyz;
                    float b = dot( to, v ), e = dot( v, v ), f = dot( to, w );
                    float s = clamp( ( dot( v, w ) - b * f ) / max( e - b * b, 1e-4 ), 0.0, 1.0 );
                    float t = max( s * b - f, 0.0 );
                    float gap = length( w + to * t - v * s );
                    float soft = 0.05 + 0.035 * t;
                    light *= 1.0 - 0.85 * ( 1.0 - smoothstep( floodLow[k].w - soft, floodLow[k].w + soft, gap ) ) *
                                       smoothstep( 0.0, 0.15, t );
                }
            }
            sum += light;
        }
    }
    return poolLight( sum, here );
}

void main()
{
#ifdef BACKDEBUG
    // The test of the windings (COLDGOLD_BACKFACES=1, nothing culled): a face seen from behind shows magenta, as it
    // would vanish with the back faces culled (the ghosts, the trees and the boards are two-sided by design); its green
    // says its surface (SurfaceE times four). It is pushed back a little (a step of the depth buffer is not enough with
    // the samples), so that the front of a sheet built with both its sides still covers its own back.
    bool twoFaced = mode == 9 || mode == 10 || mode == 15;
    gl_FragDepth = gl_FragCoord.z + ( gl_FrontFacing || twoFaced ? 0.0 : 4e-5 );
    if ( !gl_FrontFacing && !twoFaced )
    {
        finalColor = vec4( 1.0, float( mode ) * 4.0 / 255.0, 1.0, 1.0 );
        return;
    }
#endif
    // The position's change to the next pixel, for the detail's looks (here, where every pixel passes).
    vec3 dpx = dFdx( fragPos ), dpy = dFdy( fragPos );
    if ( mode == 5 )
    {
        // A lamp: its own light.
        finalColor = vec4( fragColor.rgb * colDiffuse.rgb * 1.6, 1.0 );
        return;
    }
    if ( mode == 16 )
    {
        // A video wall or a lit banner: its picture shining on its own (an LED wall, a little dimmer than sunlit
        // snow), the grid of its pixels showing when it is seen up close, the haze over it with the distance.
        vec3  pic = texture( texture0, fragUv ).rgb;
        vec2  px = fragUv * vec2( textureSize( texture0, 0 ) );
        vec2  cell = abs( fract( px ) - 0.5 );
        float near = clamp( 1.0 - 2.0 * max( fwidth( px.x ), fwidth( px.y ) ), 0.0, 1.0 );
        float grid = mix( 1.0, 0.62 + 0.38 * ( 1.0 - smoothstep( 0.3, 0.5, max( cell.x, cell.y ) ) ), near );
        vec3  lit = pic * grid * 0.92;
        float haze = 1.0 - exp( -length( fragPos - camPos ) * fogDensity );
        finalColor = vec4( mix( lit, fogColor, clamp( haze, 0.0, 1.0 ) ), 1.0 );
        return;
    }
    if ( mode == 9 )
    {
        // A ghost: pale blue glass, its rim brighter.
        vec3  gn = normalize( fragNormal );
        float rim = 1.0 - abs( dot( gn, normalize( camPos - fragPos ) ) );
        finalColor = vec4( mix( vec3( 0.35, 0.65, 1.0 ), vec3( 0.85, 0.95, 1.0 ), rim ), 0.16 + 0.6 * rim * rim );
        return;
    }
    vec3 n = normalize( fragNormal );
    // The trees' far pictures and their two-faced cards look the same from both sides; the rest shows its back.
    if ( !gl_FrontFacing && !( mode == 10 && fragUv2.y > 1.5 ) ) n = -n;
    vec3 base = fragColor.rgb * colDiffuse.rgb;
    if ( mode == 15 )
    {
        // A board, a banner, a flag: its cell of the lettered atlas, mirrored back on its far side (a flag keeps its
        // mirror image there, as a real one).
        vec2 uv = fragUv;
        if ( !gl_FrontFacing && fragUv2.x > 0.0 ) uv.x = fragUv2.x - uv.x;
        base *= texture( boardTex, uv ).rgb;
    }
    vec3 paint = vec3( 0.0 );
    float paintCover = 0.0;
    float glow = 0.0;
    float treeAlpha = 1.0;

#ifdef TREES
    if ( mode == 10 && fragUv2.y > 0.5 )
    {
        // A tree's textured parts: the branch cards, the bark and the top from the atlas (texture0), the far
        // pictures from the ones baked at the start (texture1). Cut out where the picture is empty; its cover is
        // raised with the mipmap level, so the twigs do not thin out with the distance. Near and far hand over
        // pixel by pixel in a fixed pattern (fragUv2.x: how far the hand-over is), so the two never both show.
        vec2  uv = fragUv;
        bool  far = fragUv2.y > 1.5 && fragUv2.y < 2.5;
        vec4  t = far ? texture( texture1, uv ) : texture( texture0, uv );
        vec2  size = vec2( far ? textureSize( texture1, 0 ) : textureSize( texture0, 0 ) );
        vec2  dx = dFdx( uv * size ), dy = dFdy( uv * size );
        float mip = max( 0.0, 0.5 * log2( max( max( dot( dx, dx ), dot( dy, dy ) ), 1e-8 ) ) );
        float cover = t.a * ( 1.0 + 0.28 * mip );
        float dither = fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( 0.06711056, 0.00583715 ) ) ) );
        // Multisampled, the edge of the cut-out is a sharp ramp over about a pixel that the samples share out (the
        // twigs' edges smooth, not stair-stepped); else a plain cut at a half.
        treeAlpha = treeCover > 0.5 ? clamp( ( cover - 0.5 ) / max( fwidth( cover ), 1e-4 ) + 0.5, 0.0, 1.0 )
                                    : step( 0.5, cover );
        if ( treeAlpha <= 0.0 || ( far ? dither >= fragUv2.x : dither < fragUv2.x ) ) discard;
        base *= t.rgb;
        if ( treeBake > 0.5 )
        {
            // Baking the far pictures: the colour alone, no light.
            finalColor = vec4( base, 1.0 );
            return;
        }
        if ( !gl_FrontFacing && fragUv2.y < 1.5 )
        {
            // A branch seen from below: its underside, dark needles, no snow on it.
            float snow = smoothstep( 0.35, 0.7, min( base.r, min( base.g, base.b ) ) );
            base = mix( base, vec3( 0.05, 0.08, 0.06 ), snow ) * 0.75;
        }
    }
#endif
    float gloss = 0.0;   // BODY: the lycra's sheen (the suit, not the skin, gloves, boots)

    if ( mode == 11 )
    {
        // A spectator (Crowd.h): the body dressed by the rest pose's position - bobble hat or bare head, the face as
        // painted (the nation's colours on the cheeks), a jacket in one of six cuts, trousers or a one-piece ski suit,
        // knitted gloves, boots - and the things it carries. The far pictures are painted from here (fanBake).
        if ( fanHidden( fanB.w ) ) discard;
        int  style = int( fanB.y + 0.5 ), part = int( fanB.z + 0.5 ), cut = ( style >> 6 ) & 7;
        bool female = ( style & 16384 ) != 0;
        vec3 jacket = unpackRgb( fanA.x ), stripe = unpackRgb( fanA.y ), legs = unpackRgb( fanA.z ), hat = unpackRgb( fanA.w );
        vec3 skinTint = unpackRgb( fanB.x );
        float y = objPos.y / ( female ? 0.977 : 1.0 ), ax = abs( objPos.x ) / ( female ? 0.91 : 1.0 );
        // The region, for the pictures: 0 jacket, 1 legs, 2 hat (and scarf, gloves), 3 skin, 4 cloth, 5 dark.
        int  region = 0;
        bool chest = false, yoke = false;
        float knit = 0.92 + 0.08 * noise( objPos.xy * 90.0 + objPos.z * 31.0 );
        if ( part == 0 )
        {
            chest = y > 1.21 && y < 1.33 && ax < 0.21;
            yoke = y > 1.37 && ax < 0.30;
            if ( y > 1.52 + 0.6 * max( ax - 0.07, 0.0 ) )
            {
                region = 3;
                base = texture( texture0, fragUv ).rgb * skinTint;
                // Face paint: two bands on each cheek.
                if ( ( style & 512 ) != 0 && objPos.z > 0.045 && ax > 0.022 && ax < 0.052 )
                {
                    float h = y - 1.668;
                    if ( abs( h ) < 0.016 ) base = h > 0.0 ? stripe : hat;
                }
            }
            else if ( ax > 0.665 )
            {
                region = 2;   // knitted gloves, a set with the hat
                base = hat * knit;
            }
            else if ( y < 0.13 )
            {
                region = 5;   // boots
                base = vec3( 0.20, 0.16, 0.13 );
            }
            else if ( y < 0.975 )
            {
                region = 1;
                base = ( cut == 4 ? jacket : legs ) * knit;
                // The ski suit's stripe down the outside of the legs.
                if ( cut == 4 && ax > 0.165 ) base = stripe;
            }
            else
            {
                base = jacket;
                if ( ( cut == 1 && chest ) || ( cut == 2 && yoke ) ) base = stripe;
                if ( cut == 3 && ax > 0.24 && ( abs( ax - 0.40 ) < 0.016 || abs( ax - 0.46 ) < 0.016 ) ) base = stripe;
                if ( cut == 4 && ax > 0.24 && objPos.y > 1.47 ) base = stripe;
                if ( cut == 5 && y > 1.19 && y < 1.35 && ax < 0.21 )
                {
                    // A Nordic sweater's band: little diamonds between two lines.
                    vec2 c = fract( vec2( objPos.x * 30.0, ( y - 1.19 ) * 30.0 ) ) - 0.5;
                    bool line = abs( y - 1.2 ) < 0.008 || abs( y - 1.34 ) < 0.008;
                    if ( line || ( y > 1.22 && y < 1.32 && abs( c.x ) + abs( c.y ) < 0.28 ) ) base = stripe;
                }
                if ( ax > 0.635 ) base = stripe;                     // the cuffs
                if ( y < 1.01 ) base *= 0.72;                        // the waistband
                if ( objPos.z > 0.0 && ax < 0.005 && y < 1.5 ) base *= 0.6;   // the zip
                base *= knit;
            }
        }
        else if ( part == 1 )
        {
            region = 2;   // the hat: ribbed, its turned-up brim in a band of the stripe's colour
            base = hat * ( 0.86 + 0.14 * ( 0.5 + 0.5 * sin( fragUv.x * 150.0 ) ) );
            if ( fragUv.y < 0.28 && ( style & 1 ) != 0 && abs( fragUv.y - 0.14 ) < 0.05 ) base = stripe;
        }
        else if ( part == 2 )
        {
            region = 2;
            base = stripe * ( 0.8 + 0.2 * noise( objPos.xy * 300.0 ) );
        }
        else if ( part == 3 )
        {
            region = 2;   // the scarf: knitted, striped across
            base = ( fract( fragUv.x * 5.0 ) < 0.3 ? stripe : hat ) * knit;
        }
        else if ( part == 4 )
        {
            region = 5;
            base = vec3( 0.78, 0.66, 0.50 );
        }
        else if ( part == 8 )
        {
            region = 5;
            base = vec3( 0.07, 0.07, 0.09 );
        }
        else
        {
            region = 4;   // flag, banner, held scarf: the flag atlas
            base = texture( texture1, fragUv ).rgb;
        }
        if ( fanBake == 1 )
        {
            finalColor = vec4( region == 0 ? 1.0 : 0.0, region == 1 ? 1.0 : 0.0, region == 2 ? 1.0 : 0.0, 1.0 );
            return;
        }
        if ( fanBake == 2 )
        {
            finalColor = vec4( octEncode( n ), region == 3 ? 1.0 : 0.0, region == 4 ? 1.0 : 0.0 );
            return;
        }
        if ( fanBake == 3 )
        {
            vec2 cloth = region == 4 ? fragUv : vec2( 0.0 );
            finalColor = vec4( region == 0 && chest ? 1.0 : 0.0, region == 0 && yoke ? 1.0 : 0.0, cloth );
            return;
        }
    }
    if ( mode == 12 )
    {
        // A spectator far away (Crowd.h): its picture's masks coloured in its own colours, lit by the picture's
        // normals turned to its facing.
        // Both rings of pictures (objPos: the upper ring's place, its share).
        vec4 m1 = mix( texture( texture0, fragUv ), texture( texture0, objPos.xy ), objPos.z );
        if ( m1.a < 0.5 || fanHidden( fanB.w ) ) discard;
        vec4 m2 = mix( texture( texture1, fragUv ), texture( texture1, objPos.xy ), objPos.z );
        vec4 m3 = mix( texture( texture2, fragUv ), texture( texture2, objPos.xy ), objPos.z );
        int  style = int( fanB.y + 0.5 ), cut = ( style >> 6 ) & 7;
        vec3 jacket = unpackRgb( fanA.x ), stripe = unpackRgb( fanA.y ), legs = unpackRgb( fanA.z ), hat = unpackRgb( fanA.w );
        float band = cut == 1 ? m3.r : cut == 2 ? m3.g : cut == 5 ? m3.r * 0.45 : 0.0;
        vec3 cloth = m2.a > 0.004 ? texture( texture3, fragColor.xy + clamp( m3.ba / m2.a, 0.02, 0.98 ) * fragColor.zw ).rgb : vec3( 0.0 );
        vec3 skin = unpackRgb( fanB.x ) * vec3( 0.80, 0.57, 0.45 );
        float dark = max( m1.a - m1.r - m1.g - m1.b - m2.b - m2.a, 0.0 );
        base = ( jacket * ( m1.r - band ) * 0.95 + stripe * band + ( cut == 4 ? jacket : legs ) * m1.g * 0.96 +
                 hat * m1.b * 0.96 + skin * m2.b + cloth * m2.a + vec3( 0.20, 0.16, 0.13 ) * dark ) / m1.a;
        // The bodies darken each other in the frame's ambient occlusion, a flat picture hardly: as much less light.
        base *= fanShade;
        vec3 l = octDecode( m2.xy );
        n = vec3( fragUv2.x * l.x + fragUv2.y * l.z, l.y, -fragUv2.y * l.x + fragUv2.x * l.z );
    }

    if ( mode == 4 )
    {
        // The suit (suitStyle): the players' own layouts, or a nation's design in its colours - a chevron, a band,
        // a sash, side panels, the flag's pales, a Nordic cross, a disc, the Swiss cross, two halves, a wedge,
        // stripes, a yoke - its panels cut clean and sewn: darker seams where they meet and along the cut (the
        // raglan sleeves, the sides, the waist, the zip). Gloves and boots; the head keeps the body's own texture.
        float y = objPos.y, ax = abs( objPos.x ), sx = objPos.x;
        vec3 tex = texture( texture0, fragUv ).rgb;
        // Only the head and the neck keep the skin; the line falls steeply to the sides, so the shoulders are suit.
        bool skin = y > 1.52 + 0.6 * max( ax - 0.07, 0.0 );
        bool arm = ax > 0.17 && y > 1.32;
        // (The sleeves' front stripe: the athletes' arms lie 8 cm further back in the T-pose than the old bodies'.)
        float zc = arm ? -0.10 : -0.02;
        bool  front = objPos.z > zc;
        // A figure skating costume (13): a V neckline in front, bare hands.
        if ( suitStyle == 13 && ( ( front && !arm && y > 1.38 + 1.3 * ax ) || ax > 0.635 ) ) skin = true;
        if ( skin )
            base = tex;
        else if ( ax > 0.64 )
            base = vec3( 0.08, 0.08, 0.09 );
        else if ( y < 0.14 )
            base = vec3( 0.12, 0.12, 0.13 );
        else
        {
            vec3  col = suitA;
            float seam = 1e3;   // how far the nearest seam is (m)
            float d = 1e3;      // a panel's edge: its distance (the seam along it)
            if ( suitStyle == 0 )
            {
                // The players' layouts: a band across the chest, the sleeves' fronts, legs of their own, a stripe
                // at the knees.
                if ( y > 1.18 && y < 1.32 ) col = suitB;
                if ( arm && front ) col = suitB;
                // (Drawn for knees at 0.542 m: on another body the stripe and the legs' panel move with its knees.)
                float kd = kneeY > 0.1 ? kneeY - 0.542 : 0.0;
                if ( y < 0.62 + kd ) col = suitC;
                if ( abs( y - 0.55 - kd ) < 0.03 ) col = suitB;
                d = min( min( abs( y - 1.18 ), abs( y - 1.32 ) ), abs( y - 0.62 - kd ) );
                if ( arm ) d = min( d, abs( objPos.z - zc ) );
            }
            else if ( suitStyle == 13 )
            {
                // A figure skating costume: the bodice and the sleeves in the first colour, sequins in the second
                // along the neckline, round the waist and at the cuffs (glinting), the legs from the hips in the
                // third (tights or trousers).
                float neck = abs( y - ( 1.38 + 1.3 * ax ) );
                bool  trim = ( front && !arm && neck < 0.016 ) || abs( y - 0.985 ) < 0.022 || ( arm && ax > 0.60 && ax < 0.635 );
                if ( y < 0.96 ) col = suitC;
                if ( trim ) col = suitB * ( 1.0 + 0.9 * step( 0.86, noise( objPos.xy * 420.0 + objPos.z * 130.0 ) ) );
                d = min( abs( y - 0.96 ), front && !arm ? neck : 1e3 );
            }
            else
            {
                // A nation's design; the legs below the hips in the third colour unless the design runs on.
                if ( y < 0.95 ) col = suitC;
                if ( suitStyle == 1 )
                {
                    // A chevron from the shoulders down to the breastbone, the accent along its middle; a stripe
                    // of the second colour down the outside of the legs.
                    float v = ( y - 1.12 ) - ax * 0.9;
                    if ( !arm && abs( v - 0.13 ) < 0.06 && y > 0.95 ) col = abs( v - 0.13 ) < 0.018 ? suitD : suitB;
                    if ( !arm ) d = abs( abs( v - 0.13 ) - 0.06 );
                    if ( y < 0.95 && ax > 0.15 ) col = suitB;
                    if ( y < 0.95 ) d = min( d, abs( ax - 0.15 ) );
                }
                else if ( suitStyle == 2 )
                {
                    // A band of the flag round the chest and the upper arms.
                    float band = arm ? abs( ax - 0.32 ) - 0.06 : abs( y - 1.30 ) - 0.09;
                    if ( band < 0.0 ) col = suitB;
                    d = abs( band );
                }
                else if ( suitStyle == 3 )
                {
                    // A sash from the right shoulder down to the left hip, edged in the accent.
                    float s = ( y - 1.15 ) + sx * 0.9;
                    if ( !arm && abs( s ) < 0.07 && y > 0.95 ) col = abs( s ) > 0.052 ? suitD : suitB;
                    if ( !arm ) d = abs( abs( s ) - 0.07 );
                }
                else if ( suitStyle == 4 )
                {
                    // Side panels from the armpits down the outer legs, piped in the accent; the sleeves' backs.
                    float side = abs( objPos.z + 0.02 ) - 0.04;
                    bool  body = !arm && y < 1.40 && ( y > 0.95 ? ax > 0.13 : ax > 0.15 );
                    if ( body && side < 0.0 ) col = side > -0.01 ? suitD : suitB;
                    if ( body ) d = abs( side );
                    if ( arm && !front ) col = suitB;
                }
                else if ( suitStyle == 5 )
                {
                    // The flag's three pales on the left of the chest, the arms in the third colour.
                    float u = ( sx - 0.03 ) / 0.15;
                    bool  inside = front && !arm && u > 0.0 && u < 1.0 && abs( y - 1.24 ) < 0.11;
                    if ( inside ) col = u < 0.333 ? suitB : u < 0.667 ? vec3( 0.96 ) : suitD;
                    if ( front && !arm ) d = max( abs( u - 0.5 ) * 0.15 - 0.075, abs( y - 1.24 ) - 0.11 );
                    if ( front && !arm && inside ) d = min( abs( d ), min( abs( u - 0.333 ), abs( u - 0.667 ) ) * 0.15 );
                    if ( arm ) col = suitC;
                    d = abs( d );
                }
                else if ( suitStyle == 6 )
                {
                    // A Nordic cross on the chest and the back, its upright off the middle, the inner cross in the
                    // accent; a band of the second colour round the upper arms.
                    float c = min( abs( sx + 0.05 ), abs( y - 1.27 ) );
                    if ( !arm && c < 0.045 && y > 0.97 ) col = c < 0.018 ? suitD : suitB;
                    if ( !arm && y > 0.97 ) d = abs( c - 0.045 );
                    if ( arm && abs( ax - 0.30 ) < 0.03 ) col = suitB;
                    if ( arm ) d = abs( abs( ax - 0.30 ) - 0.03 );
                }
                else if ( suitStyle == 7 )
                {
                    // A disc on the chest, the sleeves in the accent.
                    float r = length( vec2( sx, y - 1.25 ) ) - 0.10;
                    if ( front && !arm && r < 0.0 ) col = suitB;
                    if ( front && !arm ) d = abs( r );
                    if ( arm ) col = suitD;
                }
                else if ( suitStyle == 8 )
                {
                    // The Swiss cross on the chest, a band of it on the sleeves.
                    float c = max( min( ax, abs( y - 1.25 ) ) - 0.028, max( ax, abs( y - 1.25 ) ) - 0.09 );
                    if ( front && !arm && c < 0.0 ) col = suitB;
                    if ( front && !arm ) d = abs( c );
                    if ( arm && abs( ax - 0.40 ) < 0.025 ) col = suitB;
                }
                else if ( suitStyle == 9 )
                {
                    // Two halves: the upper body one colour, the lower the other, a slanted line between.
                    float s = y - 1.16 - sx * 0.25;
                    if ( y > 0.95 ) col = s > 0.0 ? suitA : suitB;
                    if ( arm ) col = suitA;
                    if ( !arm ) d = abs( s );
                }
                else if ( suitStyle == 10 )
                {
                    // The flag: the upper body one colour, the lower the other, a wedge of the accent from the
                    // right side to the middle.
                    float w = ( 0.05 - sx ) * 0.85 - abs( y - 1.18 );
                    if ( y > 0.95 && !arm ) col = y > 1.18 ? suitA : suitB;
                    if ( !arm && y > 0.95 && w > 0.0 && sx > -0.22 ) col = suitD;
                    if ( !arm && y > 0.95 ) d = min( abs( w ), w > 0.0 ? 1e3 : abs( y - 1.18 ) );
                }
                else if ( suitStyle == 11 )
                {
                    // Stripes round the arms and the legs, a band of the accent across the chest.
                    float st = fract( ( arm ? ax : y ) * 9.0 );
                    if ( arm || y < 0.95 ) col = st < 0.5 ? suitB : suitD;
                    if ( arm || y < 0.95 ) d = min( abs( st - 0.5 ), min( st, 1.0 - st ) ) / 9.0;
                    if ( !arm && y > 0.95 && abs( y - 1.36 ) < 0.04 ) col = suitD;
                    if ( !arm && y > 0.95 ) d = min( d, abs( abs( y - 1.36 ) - 0.04 ) );
                }
                else
                {
                    // A yoke over the shoulders and the arms, side panels below it.
                    float yoke = 1.36 - y + ( arm ? 0.0 : ax * 0.2 );
                    if ( yoke < 0.0 || arm ) col = suitB;
                    bool side = !arm && abs( objPos.z + 0.02 ) < 0.035 && y > 0.60 && ax > 0.13;
                    if ( side ) col = suitB;
                    d = arm ? 1e3 : abs( yoke );
                }
            }
            seam = d;
            // The cut's own seams: the raglan from the neck to the armpit, the sides, the waist, the zip in front.
            if ( ax > 0.12 && ax < 0.30 && y > 1.30 ) seam = min( seam, abs( ( y - 1.36 ) - ( 0.42 - ax ) * 0.9 ) );
            if ( !arm && ax > 0.12 && y > 0.60 ) seam = min( seam, abs( objPos.z + 0.02 ) );
            seam = min( seam, abs( y - 0.97 ) );
            if ( front && ax < 0.003 && y > 0.97 && y < 1.50 ) seam = 0.0;
            base = col * ( 0.94 + 0.06 * noise( objPos.xy * 60.0 ) );
            base *= 1.0 - 0.32 * ( 1.0 - smoothstep( 0.0012, 0.004, seam ) );
            gloss = 1.0;
        }
        if ( !skin && colDiffuse.g < 0.5 && ax < 0.2 && y > 0.94 && y < 1.46 )
        {
            // The bib: its front and back panels side by side, the back one mirrored to read from behind.
            vec2 bu = vec2( ( front ? objPos.x + 0.2 : 0.2 - objPos.x ) * 1.25 + ( front ? 0.0 : 0.5 ), ( 1.46 - y ) / 0.52 );
            vec4 bib = texture( texture1, bu );
            base = mix( base, bib.rgb, bib.a );
        }
        if ( !skin && colDiffuse.b < 0.5 )
        {
            // Snow pressed into the suit by a fall, in clumps.
            float s = texture( texture2, vec2( ( objPos.x + 0.96 ) / 3.84 + ( front ? 0.0 : 0.5 ), ( 1.92 - y ) / 1.92 ) ).r;
            float clump = noise( objPos.xy * 22.0 + objPos.z * 9.0 ) * 0.6 + noise( objPos.xy * 80.0 ) * 0.4;
            base = mix( base, vec3( 0.90, 0.93, 0.98 ), smoothstep( 0.42, 0.7, s * ( 0.45 + 1.0 * clump ) ) );
        }
    }
    if ( mode == 13 )
    {
        // A helmet (a sphere in its own space: y up, z forward): the shell in its colour, a stripe over the crown
        // in the suit's second colour edged in its third; a nation's helmet a flash of the design's accent on each
        // side.
        vec3 p = normalize( objPos );
        if ( p.y > -0.15 && abs( p.x ) < 0.17 ) base = abs( p.x ) > 0.13 ? suitC : suitB;
        if ( suitStyle > 0 && abs( p.x ) > 0.55 && p.y > -0.35 && p.y < 0.25 + 0.5 * p.z ) base = suitD;
    }
    if ( mode == 1 || mode == 3 || mode == 6 )
    {
        float g = noise( fragPos.xz * 0.7 ) * 0.55 + noise( fragPos.xz * 4.1 ) * 0.3 + noise( fragPos.xz * 17.0 ) * 0.15;
        base *= 0.90 + 0.12 * g;
    }
    if ( mode == 1 )
    {
        // The groomer's corduroy across the landing hill, faint.
        base *= 0.975 + 0.025 * sin( fragUv.x * 26.0 );
        // The landing hill's paint: a faint line every ten metres from half K on, short marks every five at the edges,
        // the K line (blue), the HS line (red) and the line to beat (green, glowing).
        float d = fragUv.x, side = abs( fragUv.y );
        float zone = step( marks.x * 0.4, d ) * step( d, marks.y + 20.0 );
        float faint = max( lines( d, 10.0, 0.07 ) * 0.7, lines( d, 5.0, 0.04 ) * 0.35 ) * zone * step( side, 1.0 );
        float edge = lines( d, 1.0, 0.05 ) * zone * step( 0.86, side ) * step( side, 1.0 ) * 0.8;
        edge = max( edge, lines( d, 5.0, 0.08 ) * zone * step( 0.72, side ) * step( side, 1.0 ) );
        vec3 blue = vec3( 0.12, 0.22, 0.55 );
        paint = blue;
        paintCover = max( faint, edge );
        float k = line( d, marks.x, 0.22 ) * step( side, 1.0 );
        if ( k > 0.0 ) { paint = mix( paint, vec3( 0.1, 0.3, 0.9 ), k ); paintCover = max( paintCover, k ); }
        float hs = line( d, marks.y, 0.22 ) * step( side, 1.0 );
        if ( hs > 0.0 ) { paint = mix( paint, vec3( 0.85, 0.08, 0.08 ), hs ); paintCover = max( paintCover, hs ); }
        if ( marks.z > 0.0 )
        {
            float t = line( d, marks.z, 0.28 ) * step( side, 1.0 );
            if ( t > 0.0 ) { paint = mix( paint, goalColor, t ); paintCover = max( paintCover, t ); glow = t * marks.w; }
        }
        base = mix( base, paint, paintCover );
    }

    if ( mode == 6 )
    {
        // A groomed race piste: the groomer's corduroy across, the bands of its passes, the grooves of earlier
        // racers near the line, blue dye at the edges, the red finish line. uv: (along, across in metres), uv2.x: half width.
        float u = fragUv.x, v = fragUv.y, hw = fragUv2.x;
        float cord = 0.5 + 0.5 * sin( v * 15.7 );
        base *= 0.965 + 0.035 * cord;
        // Patches of softer and harder snow and glassy, bluish ice along the line: they rush past at speed.
        float flow = noise( vec2( u * 0.45, v * 0.35 ) ) * 0.6 + noise( vec2( u * 1.7, v * 1.3 ) ) * 0.4;
        base *= 0.92 + 0.11 * flow;
        float icy = smoothstep( 0.60, 0.78, noise( vec2( u * 0.11 + 7.0, v * 0.22 - 3.0 ) ) ) * ( 1.0 - smoothstep( 0.5, 0.9, abs( v ) / hw ) );
        base = mix( base, base * vec3( 0.84, 0.90, 0.98 ), icy * 0.7 );
        base *= 1.0 - 0.05 * lines( v + hw, 4.2, 0.06 );
        if ( snowStreaks > 0.0 )
        {
            // The near field streaming past (a fast sport asks for it): long fine ski tracks along the piste, in
            // lanes of their own length and place, darker and bluish where an edge has cut the snow.
            float near6 = ( 1.0 - smoothstep( 5.0, 60.0, length( camPos - fragPos ) ) ) * snowStreaks;
            if ( near6 > 0.0 )
            {
                float trk = 0.0;
                for ( int i = 0; i < 3; ++i )
                {
                    float lane = v * ( 2.3 + 1.7 * float( i ) ) + 9.1 * float( i );
                    float id = floor( lane );
                    float h = hash( vec2( id, float( i ) + 11.0 ) );
                    float run = smoothstep( 0.50, 0.63, noise( vec2( u * ( 0.05 + 0.025 * float( i ) ) + h * 40.0, id * 0.41 ) ) );
                    float aa = max( fwidth( lane ), 1e-3 );
                    float f = abs( fract( lane ) - 0.2 - 0.6 * h );
                    trk = max( trk, run * ( 1.0 - smoothstep( 0.03, 0.03 + aa * 1.3, f ) ) * ( 1.0 - smoothstep( 0.2, 0.6, aa ) ) );
                }
                base = mix( base, base * vec3( 0.78, 0.85, 0.96 ), clamp( trk * 0.6, 0.0, 1.0 ) * near6 );
            }
        }
        float groove = 0.0;
        for ( int k = 0; k < 5; ++k )
        {
            float c = sin( u * 0.021 + float( k ) * 1.7 ) * hw * 0.35 + sin( u * 0.067 + float( k ) ) * 2.0 + float( k - 2 ) * 1.4;
            groove = max( groove, line( v, c - 0.11, 0.028 ) );
            groove = max( groove, line( v, c + 0.11, 0.028 ) );
        }
        base *= 1.0 - 0.16 * groove;
        float edge = line( abs( v ), hw - 0.8, 0.12 );
        base = mix( base, vec3( 0.15, 0.32, 0.80 ), edge * 0.85 );
        // Spruce twigs mark both edges every 3.5 m, a little inside the blue line.
        float cell = floor( u / 3.5 );
        float cu = ( cell + 0.5 ) * 3.5 + ( hash( vec2( cell, sign( v ) ) ) - 0.5 ) * 1.2;
        // Small and light, and gone when near the camera (big dark blobs in the screen's corners looked like smudges on the lens).
        float twig = 1.0 - smoothstep( 0.55, 1.0, length( vec2( ( u - cu ) / 0.34, ( abs( v ) - ( hw - 1.8 ) ) / 0.13 ) ) );
        twig *= smoothstep( 7.0, 16.0, length( fragPos - camPos ) );
        base = mix( base, vec3( 0.20, 0.36, 0.24 ), twig * 0.7 );
        float finish = line( u, marks.x, 0.35 ) * step( abs( v ), hw );
        base = mix( base, vec3( 0.85, 0.08, 0.08 ), finish );
    }
    if ( mode == 7 )
    {
        // The bob channel's ice: uv (along, angle), uv2 (radius, the lip's distance from the floor's middle, along
        // the ice). Runner grooves on the floor, wear, a blue line low on the walls, a red one under the lip, a tick every
        // ten metres, a green mark every fifty - all in metres, so they keep their size in the high curves.
        float s = fragUv.x, arc = fragUv.y * fragUv2.x, a = abs( arc ), lip = fragUv2.y;
        float groove = max( line( arc, 0.27, 0.02 ), line( arc, -0.27, 0.02 ) );
        groove = max( groove, 0.5 * max( line( arc, 0.34, 0.012 ), line( arc, -0.34, 0.012 ) ) );
        float wear = noise( vec2( s * 0.05, arc * 6.0 ) );
        // Scratches and frost on the ice, a metre or two long: they flicker past at speed.
        float scratch = noise( vec2( s * 1.3, arc * 9.0 ) ) * 0.6 + noise( vec2( s * 0.4, arc * 3.0 ) ) * 0.4;
        base *= 1.0 - 0.12 * groove - 0.05 * wear - 0.08 * scratch;
        if ( snowStreaks > 0.0 )
        {
            // The near field streaming past (a fast sport asks for it): long fine scratches along the ice in lanes of their
            // own length and place, bluish where the runners have cut it; they rush past the camera at speed.
            float near7 = ( 1.0 - smoothstep( 4.0, 45.0, length( camPos - fragPos ) ) ) * snowStreaks;
            if ( near7 > 0.0 )
            {
                float lane = arc * 5.0;
                float id = floor( lane );
                float h = hash( vec2( id, 5.0 ) );
                float run = smoothstep( 0.46, 0.60, noise( vec2( s * 0.07 + h * 40.0, id * 0.37 ) ) );
                float aa = max( fwidth( lane ), 1e-3 );
                float f = abs( fract( lane ) - 0.5 );
                float trk = run * ( 1.0 - smoothstep( 0.05, 0.05 + aa * 1.3, f ) ) * ( 1.0 - smoothstep( 0.2, 0.6, aa ) );
                base = mix( base, base * vec3( 0.78, 0.86, 0.97 ), clamp( trk * 0.6, 0.0, 1.0 ) * near7 );
            }
        }
        base = mix( base, vec3( 0.15, 0.32, 0.85 ), line( a, 0.85, 0.03 ) * 0.9 );
        base = mix( base, vec3( 0.85, 0.10, 0.12 ), line( a, lip - 0.35, 0.035 ) * 0.75 );
        float wall = step( 1.0, a ) * step( a, lip - 0.55 );
        base *= 1.0 - lines( s, 10.0, 0.05 ) * wall * 0.35;
        base = mix( base, vec3( 0.2, 0.6, 0.4 ), lines( s, 50.0, 0.08 ) * wall * step( a, 1.8 ) * 0.6 );
        // Painted boards in a band under the lip, 4 m long every 6 m, in the track's colours.
        float seg = floor( s / 6.0 ), fs = fract( s / 6.0 );
        float board = step( max( 1.3, lip - 1.7 ), a ) * step( a, lip - 0.75 ) * step( 0.17, fs ) * step( fs, 0.83 );
        float pick = hash( vec2( seg, 3.0 ) );
        vec3 paintB = pick < 0.34 ? vec3( 0.10, 0.22, 0.60 ) : ( pick < 0.67 ? vec3( 0.80, 0.12, 0.15 ) : vec3( 0.95, 0.72, 0.12 ) );
        base = mix( base, paintB, board * 0.6 );
    }
    if ( mode == 8 )
    {
        // A curling sheet: uv (metres along from the near hack, across). Pebbled ice, the two houses (the blue twelve-
        // foot ring, the white eight-foot, the red four-foot, the button), tee, hog, back and centre lines.
        float x = fragUv.x, z = fragUv.y;
        if ( x < -150.0 )
        {
          if ( detailOn > 0.5 && length( camPos - fragPos ) < 80.0 )
          {
            // The speed skating oval: uv = ( -200 - metres along the track, metres across ). Long cuts along the lanes,
            // the herringbone of the pushes crossing them, worn and frosted patches: white where skates have cut it.
            float u = -200.0 - x, v = z;
            float scr = 0.0;
            for ( int i = 0; i < 3; ++i )
            {
                float lane = v * ( 9.0 + 6.0 * float( i ) ) + 13.7 * float( i );
                float id = floor( lane );
                float h = hash( vec2( id, float( i ) + 3.0 ) );
                float run = smoothstep( 0.50, 0.62, noise( vec2( u * ( 0.10 + 0.03 * float( i ) ) + h * 50.0, id * 0.37 ) ) );
                float aa = max( fwidth( lane ), 1e-3 );
                float f = abs( fract( lane ) - 0.2 - 0.6 * h );
                scr = max( scr, run * ( 1.0 - smoothstep( 0.03, 0.03 + aa * 1.3, f ) ) * ( 1.0 - smoothstep( 0.2, 0.6, aa ) ) );
            }
            if ( detailOn > 1.5 )
            for ( int i = 0; i < 2; ++i )
            {
                float lane = ( v + ( i == 0 ? 0.34 : -0.34 ) * u ) * 3.2;
                float id = floor( lane );
                float h = hash( vec2( id, 7.0 + float( i ) ) );
                float run = smoothstep( 0.58, 0.68, noise( vec2( u * 0.07 + h * 30.0, id * 0.53 + float( i ) * 9.0 ) ) );
                float aa = max( fwidth( lane ), 1e-3 );
                float f = abs( fract( lane ) - 0.2 - 0.6 * h );
                scr = max( scr, 0.8 * run * ( 1.0 - smoothstep( 0.025, 0.025 + aa * 1.3, f ) ) * ( 1.0 - smoothstep( 0.2, 0.6, aa ) ) );
            }
            if ( detailOn > 1.5 )
            {
                float wear = noise( vec2( u * 0.045, v * 0.9 ) ) * 0.6 + noise( vec2( u * 0.21, v * 2.3 ) ) * 0.4;
                base *= 0.90 + 0.12 * wear;
            }
            base = mix( base, vec3( 0.99, 0.995, 1.0 ), clamp( scr * 0.7, 0.0, 1.0 ) );
          }
        }
        else
        {
        float pebble = noise( fragUv * 90.0 ) * 0.6 + noise( fragUv * 23.0 ) * 0.4;
        base *= 0.95 + 0.06 * pebble;
        for ( int k = 0; k < 2; ++k )
        {
            float tee = k == 0 ? 3.66 : 38.41;
            float r = length( vec2( x - tee, z ) );
            float fw = max( fwidth( r ), 1e-4 );
            float blue = smoothstep( 1.22 - fw, 1.22 + fw, r ) * ( 1.0 - smoothstep( 1.829 - fw, 1.829 + fw, r ) );
            float red = smoothstep( 0.152 - fw, 0.152 + fw, r ) * ( 1.0 - smoothstep( 0.61 - fw, 0.61 + fw, r ) );
            base = mix( base, vec3( 0.10, 0.30, 0.78 ), blue * 0.92 );
            base = mix( base, vec3( 0.82, 0.10, 0.12 ), red * 0.92 );
            base = mix( base, vec3( 0.12, 0.12, 0.16 ), line( x, tee, 0.008 ) * step( abs( z ), 2.3 ) );
        }
        base = mix( base, vec3( 0.82, 0.10, 0.12 ), max( line( x, 10.06, 0.05 ), line( x, 32.01, 0.05 ) ) );
        base = mix( base, vec3( 0.12, 0.12, 0.16 ), max( line( x, 1.83, 0.009 ), line( x, 40.24, 0.009 ) ) );
        base = mix( base, vec3( 0.12, 0.12, 0.16 ), line( z, 0.0, 0.007 ) * step( 0.0, x ) * step( x, 42.07 ) );
        }
    }
    vec3  nShape = n;       // the surface's own shape, before the detail bends it
    bool  snowy = mode == 1 || mode == 3 || mode == 6;
    float polished = 0.0;   // snow: how much of it is wind crust or ice, which shines
    float bare = 0.0;       // ... and how much of it is rock
    vec3  nRelief = n;      // ... its normal with the drifts and tracks, without the grain
    if ( detailOn > 0.5 && ( ( mode >= 6 && mode <= 8 ) || mode == 1 || mode == 3 || mode == 14 || iceGloss > 0.5 ) )
    {
        // The fine detail of the near surfaces (a tile of their material, fading out far away, where it would only
        // shimmer): the snow's grain, the groomer's corduroy on the pistes, scratches on the ice, the grain of wood,
        // rock where the snow gives way to it, painted metal and concrete on the buildings.
        float dist = length( camPos - fragPos );
        float g = 1.0;
        if ( snowy )
        {
            // What the wind and the skiers have made of it, near and far; groomed snow keeps little of the wind.
            vec3 wind = windSnow( mode == 3 ? 0.62 - 0.36 * snowBuilt : mode == 1 ? 0.24 : 0.20, n );
            base *= wind.x;
            polished = smoothstep( 0.60, 0.90, wind.y ) * ( mode == 3 ? 0.55 : 0.25 );
            if ( mode == 6 )
            {
                vec2  d1 = dFdx( fragUv ), d2 = dFdy( fragUv );
                float det = d1.x * d2.y - d2.x * d1.y;
                if ( abs( det ) > 1e-12 )
                {
                    vec3  along = normalize( ( dpx * d2.y - dpy * d1.y ) / det + vec3( 1e-6 ) );
                    vec3  across = normalize( ( dpy * d1.x - dpx * d2.x ) / det + vec3( 1e-6 ) );
                    float middle = 1.0 - smoothstep( 0.40, 0.95, abs( fragUv.y ) / max( fragUv2.x, 1.0 ) );
                    float much = 0.10 + 0.62 * snowWear * middle;
                    vec2  worn = wornSnow( fragUv, much, along, across, n );
                    base *= worn.x;
                    float ice = worn.y * much;
                    base = mix( base, base * vec3( 0.86, 0.92, 0.99 ), ice * 0.8 );
                    polished = max( polished, ice );
                }
            }
            if ( mode != 1 )
            {
                // Needles and twigs off the piste, and at its edge the snow the skiers and the groomer have pushed out,
                // lumpy and no longer clean.
                float rim = mode == 6 ? smoothstep( fragUv2.x - 2.6, fragUv2.x - 0.6, abs( fragUv.y ) ) : 0.0;
                if ( rim > 0.0 )
                {
                    float lump = noise( fragPos.xz * 2.3 ) * 0.6 + noise( fragPos.xz * 6.1 ) * 0.4;
                    base *= 1.0 - rim * ( 0.04 + 0.10 * smoothstep( 0.35, 0.75, lump ) );
                    n = normalize( n + vec3( noise( fragPos.xz * 2.3 + vec2( 0.35, 0.0 ) ) - noise( fragPos.xz * 2.3 - vec2( 0.35, 0.0 ) ), 0.0,
                                             noise( fragPos.xz * 2.3 + vec2( 0.0, 0.35 ) ) - noise( fragPos.xz * 2.3 - vec2( 0.0, 0.35 ) ) ) * 0.45 * rim );
                }
                vec2 bits = litter( fragPos.xz, ( mode == 3 ? 0.16 : 0.12 * rim ) * ( 1.0 - snowBuilt ), dist );
                base = mix( base, mix( vec3( 0.20, 0.17, 0.11 ), vec3( 0.17, 0.25, 0.15 ), bits.y ), bits.x * 0.60 );
            }
            if ( mode == 3 )
            {
                // Rock where the terrain's colour turns grey: broken up by its own relief, the snow lying on its ledges
                // and in its cracks, instead of a grey veil over the slope.
                vec3  c = fragColor.rgb;
                float lum = dot( c, vec3( 0.333 ) );
                float hue = max( c.r, max( c.g, c.b ) ) - min( c.r, min( c.g, c.b ) );
                float grey = smoothstep( 0.90, 0.62, lum ) * ( 1.0 - smoothstep( 0.12, 0.24, hue ) ) * ( 1.0 - snowBuilt );
                if ( grey > 0.02 )
                {
                    // Its patches come in every size, from a cliff to a boulder (what is smaller than a pixel is left out),
                    // the beds of the stone run level through it.
                    float px = length( dpx ) + length( dpy );
                    vec2  q1 = vec2( dot( fragPos.xz, vec2( 0.80, 0.60 ) ), fragPos.y * 1.4 ), q2 = vec2( dot( fragPos.xz, vec2( -0.60, 0.80 ) ), fragPos.y * 1.4 );
                    float cliff = noise( fragPos.xz * 0.013 + fragPos.y * 0.007 );
                    float big = 0.5 * ( noise( q1 * 0.042 ) + noise( q2 * 0.049 + 9.0 ) );
                    float seen1 = 1.0 - smoothstep( 1.2, 3.6, px ), seen2 = 1.0 - smoothstep( 0.3, 0.9, px );
                    float some = mix( 0.5, 0.5 * ( noise( q1 * 0.17 + 3.0 ) + noise( q2 * 0.19 + 21.0 ) ), seen1 );
                    float tiny = seen2 > 0.0 ? mix( 0.5, noise( q1 * 0.74 + q2 * 0.31 ), seen2 ) : 0.5;
                    float bed = noise( vec2( fragPos.y * 0.30 + big * 5.0, dot( fragPos.xz, vec2( 0.02, 0.015 ) ) ) );
                    vec3  r = nShape;
                    float grain = detail( 4.0, 8.5, 0.7, 0.45, 1.0 - smoothstep( 60.0, 160.0, dist ), dpx, dpy, r );
                    float form = ( cliff - 0.5 ) * 0.7 + ( big - 0.5 ) * 0.85 + ( some - 0.5 ) * 1.05 + ( tiny - 0.5 ) * 0.70 + ( bed - 0.5 ) * 0.45;
                    float edge = 0.04 + 0.12 * smoothstep( 0.15, 2.5, px );
                    bare = smoothstep( 0.50 - edge, 0.50 + edge, grey * 0.66 + form - ( r.y - nShape.y ) * 0.5 );
                    vec3 rock = c / max( lum, 0.05 ) * ( 0.24 + 0.16 * bed + 0.14 * some + 0.10 * tiny ) * grain;
                    // Powder clings to it, the more the flatter it lies: far off that is all one sees of its small ledges.
                    float dust = clamp( 0.16 + 0.34 * smoothstep( 0.45, 0.85, nShape.y ) + 0.45 * ( tiny - 0.5 ) + 0.35 * ( bed - 0.5 ), 0.0, 0.6 );
                    rock = mix( rock, vec3( 0.80, 0.84, 0.90 ), dust );
                    base = mix( vec3( 0.92, 0.94, 0.97 ) * wind.x, rock, bare );
                    n = normalize( mix( n, r, bare ) );
                    polished *= 1.0 - bare;
                }
            }
            nRelief = n;
            float fade = 1.0 - smoothstep( 8.0, 48.0, dist );
            if ( fade > 0.0 )
            {
                // The grain close by; groomed snow on the hill and the pistes.
                if ( bare > 0.5 )
                    g = detail( 4.0, 2.6, 0.55, 0.30, fade, dpx, dpy, n );
                else if ( mode == 6 )
                    g = detailUv( 1.0, vec2( fragUv.y, fragUv.x ), 2.2, 0.30, 0.07, fade, n ) *
                        detail( 0.0, 1.3, 0.25, 0.05, fade, dpx, dpy, n );
                else if ( mode == 1 )
                    g = detailUv( 1.0, fragPos.zx, 2.2, 0.30, 0.07, fade, n ) * detail( 0.0, 1.3, 0.25, 0.05, fade, dpx, dpy, n );
                else
                    g = detail( 0.0, 1.3, 0.35, 0.08, fade, dpx, dpy, n );
            }
        }
        else if ( mode == 7 || mode == 8 || iceGloss > 0.5 )
        {
            // The ice's scratches: white where skates and runners have cut it.
            float fade = 1.0 - smoothstep( 6.0, 40.0, dist );
            if ( fade > 0.0 ) g = detail( 2.0, 2.4, 0.12, 0.16, fade, dpx, dpy, n );
        }
        else
        {
            // Buildings: the material from the colour. White is snow (roofs, the inrun's deck), brown wood, grey
            // concrete (light) or steel (dark), every other colour painted metal.
            float fade = 1.0 - smoothstep( 6.0, 38.0, dist );
            if ( fade > 0.0 )
            {
                vec3  c = fragColor.rgb;
                float lum = dot( c, vec3( 0.333 ) );
                float sat = max( c.r, max( c.g, c.b ) ) - min( c.r, min( c.g, c.b ) );
                if ( lum > 0.80 && sat < 0.10 )
                    g = detail( 0.0, 1.3, 0.25, 0.06, fade, dpx, dpy, n );
                else if ( c.r > 0.2 && lum < 0.66 && c.g > c.r * 0.50 && c.g < c.r * 0.82 && c.b > c.r * 0.25 &&
                          c.b < c.r * 0.65 )
                    g = detail( 3.0, 1.8, 0.45, 0.32, fade, dpx, dpy, n );
                else if ( sat < 0.09 )
                    g = lum > 0.50 ? detail( 6.0, 2.2, 0.35, 0.22, fade, dpx, dpy, n )
                                   : detail( 5.0, 1.6, 0.25, 0.16, fade, dpx, dpy, n );
                else
                    g = detail( 5.0, 1.6, 0.20, 0.10, fade, dpx, dpy, n );
            }
        }
        base *= g;
    }
    float ndl = max( dot( n, sunDir ), 0.0 );
    // Needles and snow scatter the light: a tree's side away from the sun is not black.
    if ( mode == 10 ) ndl = clamp( dot( n, sunDir ) * 0.6 + 0.4, 0.0, 1.0 );
    // Snow shows its small relief more than its brightness alone would: light and shade on every ripple.
    // (The groomer's fine corduroy is strong enough as it is.)
    if ( snowy ) ndl = clamp( dot( nShape, sunDir ) + dot( nRelief - nShape, sunDir ) * 1.6 + dot( n - nRelief, sunDir ) * 0.75, 0.0, 1.25 );
    float sh = 1.0;
    if ( shadowOn > 0.5 && mode != 9 )
    {
        // The shadow map: what lies behind a caster seen from the sun (four bilinear looks, soft edges), fading out
        // at the map's border; weaker at night, when the floodlights come from all sides.
        // A far spectator's picture stands upright in the middle of the body, its shadow's picture turned to the sun
        // through the same place: it looks up from a little nearer the sun, so it does not shade itself.
        vec3 sp = mode == 12 ? fragPos + sunDir * 0.9 : fragPos;
        vec4 lp = lightVP * vec4( sp, 1.0 );
        vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
        float shade = 0.0, nearW = 0.0;
        if ( q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0 && q.z < 1.0 )
        {
            float bias = 0.00012 + 0.0005 * ( 1.0 - max( dot( n, sunDir ), 0.0 ) );
            float z = q.z - bias, o = 0.9 * shadowTexel;
            // (A tree takes one look: its needles hide the steps, and its cards are drawn over each other.)
            float lit = mode == 10 ? 4.0 * shadowTap( shadowMap, shadowTexel, q.xy, z )
                                   : shadowTap( shadowMap, shadowTexel, q.xy + vec2( -o, -o ), z ) +
                                         shadowTap( shadowMap, shadowTexel, q.xy + vec2( o, -o ), z ) +
                                         shadowTap( shadowMap, shadowTexel, q.xy + vec2( -o, o ), z ) +
                                         shadowTap( shadowMap, shadowTexel, q.xy + vec2( o, o ), z );
            vec2 e = min( q.xy, 1.0 - q.xy );
            nearW = smoothstep( 0.0, 0.22, min( e.x, e.y ) );
            shade = nearW * ( 1.0 - lit * 0.25 );
        }
        if ( shadowFar.x > 0.5 && nearW < 1.0 )
        {
            // The wide cascade where the near one fades out: the far trees and stands, one bilinear look at its
            // coarser texels, from a point pushed off the surface by about a texel.
            vec4 fp = lightVPFar * vec4( sp + n * shadowFar.z, 1.0 );
            vec3 f = fp.xyz / fp.w * 0.5 + 0.5;
            if ( f.x > 0.0 && f.x < 1.0 && f.y > 0.0 && f.y < 1.0 && f.z < 1.0 )
            {
                float lit = shadowTap( shadowMapFar, shadowFar.y, f.xy, f.z - 0.00008 );
                vec2 e = min( f.xy, 1.0 - f.xy );
                shade += ( 1.0 - nearW ) * smoothstep( 0.0, 0.12, min( e.x, e.y ) ) * ( 1.0 - lit );
            }
        }
        sh = 1.0 - shade * ( 1.0 - 0.45 * night ) * sunShade;
    }
    if ( cloudShadow.z > 0.0 && mode != 9 )
    {
        // The shadows of the clouds, drifting over the ground with the wind.
        vec2  cp = fragPos.xz * 0.006 + cloudShadow.xy;
        float c = noise( cp ) * 0.65 + noise( cp * 2.7 + 3.0 ) * 0.35;
        sh *= 1.0 - cloudShadow.z * smoothstep( 0.42, 0.68, c );
    }
    if ( shadowSize.z > 0.0 && mode != 4 )
    {
        // The jumper's shadow: an ellipse along the sun's direction through him, only behind him.
        vec3 rel = fragPos - shadowPos;
        float along = dot( rel, sunDir );
        if ( along < 0.3 )
        {
            vec3 perp = rel - sunDir * along;
            vec3 ax = shadowAxis - sunDir * dot( shadowAxis, sunDir );
            ax = normalize( ax + vec3( 1e-5 ) );
            float a = dot( perp, ax ) / shadowSize.x;
            float b = length( perp - ax * dot( perp, ax ) ) / shadowSize.y;
            float r = sqrt( a * a + b * b );
            sh = 1.0 - shadowSize.z * ( 1.0 - smoothstep( 0.45, 1.0, r ) );
        }
    }
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 );
    // At night only the arena under the floodlights is lit; the valley around falls into darkness.
    float lamp = 1.0;
    if ( night > 0.0 )
    {
        // The light falls off over the zone's own width (w), or over the hills' wide default.
        float fx0 = lampZone.w > 0.0 ? lampZone.w : 120.0, fx1 = lampZone.w > 0.0 ? lampZone.w : 160.0;
        float fz = lampZone.w > 0.0 ? lampZone.w : 90.0;
        float inX = smoothstep( lampZone.x - fx0, lampZone.x, fragPos.x ) * ( 1.0 - smoothstep( lampZone.y, lampZone.y + fx1, fragPos.x ) );
        float inZ = 1.0 - smoothstep( lampZone.z, lampZone.z + fz, abs( fragPos.z ) );
        lamp = mix( 1.0, 0.05 + 0.95 * inX * inZ * lampLevel, night );
        if ( floodCount > 0 )
        {
            vec4 pool = floodPools( fragPos, n, mode == 1 || mode == 3 || mode == 6 );
            lamp *= mode == 4 || mode == 13 ? mix( 1.0, pool.w, 0.5 ) : pool.w;
            base *= pool.rgb;
        }
    }
    vec3 col = base * ( amb * mix( 1.0, sh, 0.5 ) + sunColor * ndl * sh ) * lamp;
    float strong = ( 1.0 - night ) * clamp( dot( sunColor, vec3( 0.33 ) ) * 1.6, 0.0, 1.0 );   // how much sun there is
    float dusk = 1.0 - smoothstep( 0.32, 0.50, sunDir.y );                                       // how low it stands
    if ( snowy )
    {
        // Snow in the shade is still bright, the whole sky lies on it; under a grey sky, which comes a little from the
        // sun's side, its relief shows by that alone.
        vec3 low = normalize( vec3( sunDir.x, 0.0, sunDir.z ) + vec3( 1e-4 ) );
        vec3 sky = amb * ( 1.0 + 0.16 * strong ) * mix( 1.0, sh, mix( 0.32, 0.24, dusk ) );
        sky *= 1.0 + dot( n - nShape, low ) * mix( 0.75, 0.25, strong );
        col = base * ( sky + sunColor * ( 1.0 - 0.14 * strong ) * ndl * sh ) * lamp;
    }
    // The moon's cold light where the floodlights do not reach: the valley's snow faintly blue in the dark.
    if ( moonLight.w > 0.0 ) col += base * vec3( 0.30, 0.38, 0.60 ) * moonLight.w * max( dot( n, moonLight.xyz ), 0.0 );
    if ( mode == 1 || mode == 3 || mode == 6 )
    {
        // Snow in the sun is white (the sky's blue washed out by it), in the shade it keeps the sky's blue. Under a
        // low sun (an evening, a morning) the lit snow keeps the sun's warm pink and orange instead, and what the sun
        // does not reach - the shadows and the slopes turned away from it - takes the cold blue-violet of the sky.
        float sunny = sh * ndl * strong;
        col = mix( col, vec3( dot( col, vec3( 0.2126, 0.7152, 0.0722 ) ) ), 0.55 * sunny * ( 1.0 - 0.5 * dusk ) );
        float shade = ( 1.0 - sh * mix( 1.0, smoothstep( 0.0, 0.35, ndl ), dusk ) ) * strong;
        col *= mix( vec3( 1.0 ), mix( vec3( 0.80, 0.94, 1.17 ), vec3( 0.86, 0.93, 1.13 ), dusk ), shade );
        // Under the floodlights it is white as well, only what they do not reach is the night's blue.
        col = mix( col, dot( col, vec3( 0.2126, 0.7152, 0.0722 ) ) * vec3( 1.01, 1.0, 1.0 ), 0.55 * night * clamp( lamp, 0.0, 1.0 ) );
    }
    if ( snowy )
    {
        // Level snow is exposed just below the tone curve's shoulder, as a photographer does it: what faces the sun is
        // brighter still, what turns away darker, and only the glints are white. (A sport may take it down further.)
        float level = dot( skyAmbient * ( 1.0 + 0.16 * strong ) + sunColor * ( 1.0 - 0.14 * strong ) * max( sunDir.y, 0.0 ),
                           vec3( 0.2126, 0.7152, 0.0722 ) );
        col *= min( snowExposure, mix( 0.94, 0.93, max( strong, night ) ) / ( 1.12 * 0.94 * max( level, 0.1 ) ) );
    }
    if ( mode == 1 || mode == 3 || mode == 6 )
    {
        vec3 v = normalize( camPos - fragPos );
        vec3 h = normalize( v + sunDir );
        float spec = pow( max( dot( n, h ), 0.0 ), mix( 60.0, 150.0, polished ) ) * ( 1.0 - bare );
        // Glitter: single crystals that catch the sun at the camera, each from its own angle, so they twinkle as the
        // view moves; with the HDR frame they are bright enough to bloom.
        float near = 1.0 - smoothstep( 25.0, 90.0, length( camPos - fragPos ) ), sparkle = 0.0;
        vec2  cell = floor( fragPos.xz * 18.0 );
        if ( near > 0.0 && hash( cell ) >= 0.985 )
        {
            vec3 facet = normalize( vec3( hash( cell + 3.1 ) - 0.5, 1.2, hash( cell + 7.7 ) - 0.5 ) );
            sparkle = pow( max( dot( facet, h ), 0.0 ), 400.0 ) * ( 1.0 - bare );
        }
        col += sunColor * ( spec * ( 0.10 + 0.55 * polished ) + sparkle * 14.0 * near ) * sh * lamp;
        // Crust and ice mirror the sky where they are seen along the ground.
        float graze = pow( 1.0 - max( dot( n, v ), 0.0 ), 4.0 );
        col = mix( col, mix( skyAmbient * 1.15, fogColor, 0.5 ) * lamp, clamp( polished * ( 0.05 + 0.55 * graze ), 0.0, 0.6 ) );
    }
    if ( mode == 4 || mode == 13 )
    {
        // Lycra: a soft highlight broken by the weave and a satin sheen at grazing angles (the sky in it); the
        // helmet's shell glossier. The skin, gloves and boots keep a faint highlight.
        vec3  v = normalize( camPos - fragPos );
        vec3  h = normalize( v + sunDir );
        float weave = 0.75 + 0.25 * noise( objPos.xy * 420.0 + objPos.z * 170.0 );
        float spec = mode == 13 ? pow( max( dot( n, h ), 0.0 ), 90.0 ) * 0.9
                                : pow( max( dot( n, h ), 0.0 ), 38.0 ) * mix( 0.12, 0.34 * weave, gloss );
        float rim = pow( 1.0 - max( dot( n, v ), 0.0 ), 3.0 ) * ( mode == 13 ? 0.10 : 0.12 * gloss );
        col += ( sunColor * spec * sh + mix( skyAmbient, fogColor, 0.4 ) * rim ) * lamp;
    }
    if ( mode == 7 || mode == 8 )
    {
        // Glossy ice (iceShine()): the curling sheet pebbled, the bob channel smoother.
        col = iceShine( col, n, sh, mode == 8 ? 1.0 : 0.35 );
    }
    else if ( iceGloss > 0.5 )
        col = iceShine( col, n, sh, 0.5 );
    col += paint * glow * 0.8;
    float dist = length( fragPos - camPos );
    if ( alpenglow > 0.0 && ( mode == 1 || mode == 3 || mode == 6 ) )
    {
        // Alpenglow: at sunset the far snowy mountainsides that face the low sun turn pink-red (bare rock and the
        // trees keep their colour, the near snow its own).
        float snowy = smoothstep( 0.45, 0.75, dot( base, vec3( 0.333 ) ) );
        float w = alpenglow * smoothstep( 150.0, 900.0, dist ) * smoothstep( 0.0, 0.4, dot( n, sunDir ) ) * snowy;
        col = mix( col, dot( col, vec3( 0.2126, 0.7152, 0.0722 ) ) * vec3( 1.22, 0.66, 0.74 ), w );
    }
    if ( spindrift.w > 0.0 && ( mode == 1 || mode == 3 || mode == 6 ) )
    {
        // A storm drives loose snow low over the ground: long pale streaks along the wind, racing past and thinning
        // out with the distance, the colour of the whirling haze.
        vec2  q = vec2( dot( fragPos.xz, spindrift.xy ), dot( fragPos.xz, vec2( -spindrift.y, spindrift.x ) ) );
        float streak = noise( vec2( ( q.x - spindrift.z ) * 0.28, q.y * 1.9 ) ) * 0.6 +
                       noise( vec2( ( q.x - spindrift.z * 1.4 ) * 0.75, q.y * 4.6 + 3.0 ) ) * 0.4;
        float reach = spindrift.w * ( 1.0 - smoothstep( 30.0, 110.0, dist ) );
        float drift = smoothstep( 0.50, 0.80, streak ) * reach;
        float lull = ( 1.0 - smoothstep( 0.25, 0.50, streak ) ) * reach;
        col = mix( col * ( 1.0 - 0.10 * lull ), max( col, fogColor ) * 1.30 + 0.04, drift * 0.7 );
    }
    float depthFog = dist * fogDensity;
    if ( fogBank.z > 0.0 && mode != 5 )
    {
        // Fog lying in the valley: thick at its floor, thinning out upwards; the way through it summed along the
        // view (its density falls off exponentially with height and is even below the floor), in slowly drifting banks.
        float H = fogBank.y;
        float yc = camPos.y - fogBank.x, yf = fragPos.y - fogBank.x;
        float dy = yf - yc;
        float ec = exp( -max( yc, 0.0 ) / H ), ef = exp( -max( yf, 0.0 ) / H );
        float along = abs( dy ) > 0.05 ? ( H * ( ec - ef ) + min( yf, 0.0 ) - min( yc, 0.0 ) ) / dy : ec;
        float banks = 0.55 + 0.45 * noise( fragPos.xz * 0.012 + vec2( fogBank.w, fogBank.w * 0.4 ) );
        depthFog += fogBank.z * dist * max( along, 0.0 ) * banks;
    }
    float f = 1.0 - exp( -depthFog );
    col = mix( col, fogColor, clamp( f, 0.0, 1.0 ) );
    // (A tree's vertex alpha says what the vertex is; the tree's own is its cover.)
    finalColor = vec4( col, mode == 10 ? treeAlpha * colDiffuse.a : mode >= 11 ? 1.0 : fragColor.a * colDiffuse.a );
}
)";

/** @brief Vertex stage of the sky dome (centred on the camera). */
inline const char *SkyVs = R"(
#version 330
in vec3 vertexPosition;
uniform mat4 mvp;
out vec3 dir;
void main()
{
    dir = vertexPosition;
    gl_Position = mvp * vec4( vertexPosition, 1.0 );
}
)";

/** @brief Fragment stage of the sky: gradient, sun, a few soft clouds. */
inline const char *SkyFs = R"(
#version 330
in vec3 dir;
uniform vec3 sunDir;
uniform vec3 zenith;
uniform vec3 horizon;
uniform vec3 fogColor;
uniform float time;
uniform float night;
uniform float clouds;
uniform vec2 drift;
uniform vec3 moonDir;
uniform vec2 moon;        // its age in the cycle (0 new, 0.5 full), how bright (0: none)
uniform float aurora;     // northern lights (0 none .. 1)
uniform float alpenglow;  // the low sun's pink (0 none .. 1)
out vec4 finalColor;

float hash( vec2 p )
{
    return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 );
}

float noise( vec2 p )
{
    vec2 i = floor( p );
    vec2 f = fract( p );
    f = f * f * ( 3.0 - 2.0 * f );
    return mix( mix( hash( i ), hash( i + vec2( 1, 0 ) ), f.x ), mix( hash( i + vec2( 0, 1 ) ), hash( i + vec2( 1, 1 ) ), f.x ), f.y );
}

float fbm( vec2 p )
{
    float s = 0.0, a = 0.5;
    for ( int i = 0; i < 5; ++i ) { s += a * noise( p ); p = p * 2.03 + 7.1; a *= 0.5; }
    return s;
}

void main()
{
    vec3 d = normalize( dir );
    float h = max( d.y, 0.0 );
    vec3 col = mix( horizon, zenith, pow( h, 0.55 ) );
    float s = max( dot( d, sunDir ), 0.0 );
    // The sun (none at night, hidden behind a grey sky).
    float sun = ( 1.0 - night ) * ( 1.0 - 0.85 * clouds );
    col += vec3( 1.0, 0.92, 0.75 ) * ( pow( s, 900.0 ) * 6.0 + pow( s, 40.0 ) * 0.25 + pow( s, 6.0 ) * 0.10 ) * sun;
    if ( night > 0.0 && d.y > 0.02 )
    {
        // Stars: a few bright points, twinkling a little.
        vec2 g = d.xz / ( d.y + 0.3 ) * 260.0;
        float st = step( 0.9965, hash( floor( g ) ) );
        float tw = 0.6 + 0.4 * sin( time * 3.0 + hash( floor( g ) + 7.0 ) * 40.0 );
        col += vec3( 0.9, 0.92, 1.0 ) * st * tw * night * smoothstep( 0.02, 0.2, d.y );
    }
    if ( aurora > 0.0 && d.y > 0.0 )
    {
        // Northern lights: two curtains hanging from slowly folding lines over one part of the sky, bright green at
        // their lower edge, fading upwards into violet, with fine rays drifting along them.
        float az = atan( d.z, d.x ), el = asin( clamp( d.y, 0.0, 1.0 ) );
        float side = atan( moonDir.z, moonDir.x ) - 0.7;
        float span = smoothstep( 1.7, 0.6, abs( mod( az - side + 3.14159, 6.28318 ) - 3.14159 ) );
        for ( int k = 0; k < 2; ++k )
        {
            float fk = float( k );
            float edge = 0.17 + 0.07 * fk + 0.05 * sin( az * 2.3 + time * 0.035 + fk * 2.1 ) +
                         0.04 * noise( vec2( az * 3.1 + time * 0.02, fk * 5.0 ) );
            float h = el - edge;
            float rays = 0.45 + 0.55 * noise( vec2( az * 70.0 + time * 0.3 + fk * 13.0, fk ) );
            float a = smoothstep( -0.012, 0.012, h ) * exp( -max( h, 0.0 ) * ( 6.0 + 4.0 * fk ) ) * rays;
            vec3  c = mix( vec3( 0.12, 1.0, 0.42 ), vec3( 0.55, 0.18, 0.85 ), smoothstep( 0.03, 0.25, h ) );
            col += c * a * span * aurora * ( 0.45 - 0.15 * fk ) * night;
        }
    }
    if ( moon.y > 0.0 && d.y > -0.02 )
    {
        // The moon: a soft glow, the wider the fuller it is, and a disc lit from the side in its phase (the dark part
        // barely lighter than the sky round it: the earth's light), with its grey seas.
        float c = dot( d, moonDir );
        vec3  right = normalize( cross( moonDir, vec3( 0.0, 1.0, 0.0 ) ) ), up = cross( right, moonDir );
        vec2  q = vec2( dot( d, right ), dot( d, up ) ) / 0.014;
        float rr = dot( q, q );
        float full = 0.5 - 0.5 * cos( moon.x * 6.28318 );
        col += vec3( 0.55, 0.62, 0.82 ) * ( pow( max( c, 0.0 ), 3000.0 ) * 0.35 + pow( max( c, 0.0 ), 90.0 ) * 0.08 ) *
               moon.y * ( 0.3 + 0.7 * full );
        if ( rr < 1.0 && c > 0.0 )
        {
            vec3  sn = vec3( q, sqrt( 1.0 - rr ) );
            float a = moon.x * 6.28318;
            float lit = smoothstep( -0.06, 0.10, dot( sn, vec3( sin( a ), 0.0, -cos( a ) ) ) );
            float seas = 0.78 + 0.22 * smoothstep( 0.35, 0.65, noise( q * 2.6 + 3.0 ) * 0.7 + noise( q * 6.0 ) * 0.3 );
            vec3  disc = col * ( 1.0 - lit ) + vec3( 1.0, 0.97, 0.90 ) * ( lit * seas * 1.3 + 0.02 );
            col = mix( col, disc, moon.y * smoothstep( 1.0, 0.86, rr ) );
        }
    }
    if ( alpenglow > 0.0 )
    {
        // The Belt of Venus: opposite the low sun a pink band lies over the horizon.
        float away = smoothstep( 0.1, -0.7, dot( normalize( d.xz + vec2( 1e-4 ) ), normalize( sunDir.xz + vec2( 1e-4 ) ) ) );
        float band = smoothstep( 0.0, 0.06, d.y ) * ( 1.0 - smoothstep( 0.10, 0.32, d.y ) );
        col = mix( col, col * vec3( 1.12, 0.86, 0.96 ) + vec3( 0.10, 0.03, 0.06 ), away * band * alpenglow );
    }
    if ( d.y > 0.0 )
    {
        vec2 uv = d.xz / ( d.y + 0.15 ) * 0.9 + drift;
        float c = smoothstep( 0.55 - 0.45 * clouds, 0.85 - 0.25 * clouds, fbm( uv ) );
        vec3 cloud = mix( vec3( 0.88, 0.90, 0.94 ), vec3( 1.0 ), pow( s, 4.0 ) * sun );
        // A low sun lights the clouds from below in the horizon's colours, pink and orange, most towards the sun.
        float low = ( 1.0 - smoothstep( 0.06, 0.32, sunDir.y ) ) * sun;
        cloud = mix( cloud, horizon * vec3( 1.06, 0.92, 0.95 ) + 0.04, low * ( 0.35 + 0.5 * pow( s, 3.0 ) ) );
        cloud = mix( cloud, horizon * 0.95, clouds * 0.6 );
        cloud = mix( cloud, zenith * 1.5, night );
        col = mix( col, cloud, c * ( 0.65 + 0.3 * clouds ) * smoothstep( 0.06, 0.30, d.y ) * ( 1.0 - 0.7 * night ) );
    }
    col = mix( col, fogColor, 1.0 - smoothstep( -0.02, 0.10, d.y ) );
    finalColor = vec4( col, 1.0 );
}
)";

/** @brief Vertex stage of the panorama: a ring round the eye (uv: around, up the painting; below 0 its skirt). */
inline const char *PanoVs = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 mvp;
out vec2 fragTexCoord;
void main()
{
    fragTexCoord = vertexTexCoord;
    gl_Position = mvp * vec4( vertexPosition, 1.0 );
}
)";

/**
 * @brief Fragment stage of the panorama: the painted mountains (their sky keyed out, alpha) lit as the scene is lit.
 *        The painting is a clear winter morning; the light of the scene relative to that one tints it (warm in the
 *        evening, grey under clouds), the evening's alpenglow turns its snow pink, at night only the moon lights its
 *        snow faintly blue and the rock stays black against the stars. Haze lies over it as over the far terrain
 *        (heavy in snowfall, when only ghostly outlines remain), its foot dissolves into the haze, and the valley's fog
 *        lies round its feet as a white sea with the peaks rising out of it.
 */
inline const char *PanoFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float night;
uniform float clouds;
uniform float alpenglow;
uniform vec4 moonLight;    // towards the moon, its light (0 none)
uniform vec3 cloudShadow;  // the clouds' drift, their shadows' strength
uniform float bank;        // the valley's fog (LightS::m_bank)
uniform float turn;        // turned (0 .. 1 of a full turn)
uniform float time;

float hash( vec2 p )
{
    return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 );
}

float noise( vec2 p )
{
    vec2 i = floor( p );
    vec2 f = fract( p );
    f = f * f * ( 3.0 - 2.0 * f );
    return mix( mix( hash( i ), hash( i + vec2( 1, 0 ) ), f.x ), mix( hash( i + vec2( 0, 1 ) ), hash( i + vec2( 1, 1 ) ), f.x ), f.y );
}

void main()
{
    float u = fragTexCoord.x + turn, v = fragTexCoord.y;
    vec4  t = texture( texture0, vec2( u, 1.0 - clamp( v, 0.004, 0.996 ) ) );
    // Below the painting its skirt: the foot's haze reaching down behind the far terrain.
    float a = v < 0.0 ? 1.0 : t.a;
    if ( a < 0.004 ) discard;
    vec3  c = t.rgb;
    float lum = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
    float chroma = max( c.r, max( c.g, c.b ) ) - min( c.r, min( c.g, c.b ) );
    float snowy = smoothstep( 0.48, 0.80, lum ) * ( 1.0 - smoothstep( 0.10, 0.30, chroma ) );
    // The scene's sun and sky against a clear day's (the light the painting was made in).
    vec3 day = ( sunColor * 0.55 + skyAmbient * 0.75 ) / vec3( 0.906, 0.935, 1.002 );
    // The floodlights do not reach that far: at night the moon alone, cold on the snow, the rock nearly black.
    vec3 moon = vec3( 0.22, 0.28, 0.45 ) * ( 0.14 + 3.0 * moonLight.w ) * ( 0.30 + 0.70 * snowy );
    vec3 col = c * mix( day, moon, night );
    // The evening's alpenglow: strongest on the snow, a warm pink over the rock too.
    col = mix( col, lum * vec3( 1.30, 0.70, 0.76 ) * day, alpenglow * ( 0.35 + 0.45 * snowy ) );
    if ( cloudShadow.z > 0.0 )
    {
        // The drifting clouds' shadows wander over the far slopes too.
        float s = noise( vec2( u * 46.0 + cloudShadow.x * 9.0, v * 3.0 + cloudShadow.y * 2.0 ) ) * 0.65 +
                  noise( vec2( u * 110.0 + cloudShadow.x * 20.0, v * 7.0 ) ) * 0.35;
        col *= 1.0 - cloudShadow.z * 0.45 * smoothstep( 0.45, 0.70, s );
    }
    // The haze: as the far terrain's (much more in snowfall and under a grey sky), and the foot dissolves into it.
    float haze = 1.0 - exp( -fogDensity * mix( 1000.0, 620.0, night ) );
    haze = clamp( haze + clouds * clouds * 0.42, 0.0, 0.92 );
    haze = mix( haze, 1.0, smoothstep( 0.16, 0.0, v ) );
    col = mix( col, fogColor, haze );
    if ( bank > 0.0 )
    {
        // The valley's fog: a sea of it round the mountains' feet, its top undulating, lit from above.
        float top = min( bank * 7.0, 0.40 ) + 0.035 * ( noise( vec2( u * 38.0 + time * 0.002, 1.7 ) ) - 0.5 ) +
                    0.015 * ( noise( vec2( u * 160.0, 5.3 ) ) - 0.5 );
        float sea = 1.0 - smoothstep( top - 0.025, top + 0.012, v );
        vec3  fogTop = fogColor * ( 1.0 + 0.10 * ( 1.0 - night ) * ( 1.0 - clouds ) );
        col = mix( col, fogTop, sea );
    }
    finalColor = vec4( col, a );
}
)";

/**
 * @brief The shadow pass: depth only. With TREES (the forests' own program) a tree's cards and pictures are cut out as
 *        in the picture (the gaps between the branches let the sun through); near and far hand over at the middle of
 *        the band. (Only that program throws pixels away: the others keep the depth test ahead of the shading.)
 */
inline const char *DepthFs = R"(
#version 330
in vec2 fragUv;
in vec2 fragUv2;
uniform sampler2D texture0;
uniform sampler2D texture1;
uniform int mode;
out vec4 finalColor;
void main()
{
#ifdef TREES
    if ( mode == 10 && fragUv2.y > 0.5 )
    {
        bool  far = fragUv2.y > 1.5 && fragUv2.y < 2.5;
        float a = far ? texture( texture1, fragUv ).a : texture( texture0, fragUv ).a;
        if ( a < 0.5 || ( far ? fragUv2.x < 0.5 : fragUv2.x >= 0.5 ) ) discard;
    }
#endif
    finalColor = vec4( 1.0 );
}
)";

/**
 * @brief The multisampled frame's depth into the frame's own depth: the first sample of each pixel (a blit of a
 *        multisampled depth takes a slow way on some drivers).
 */
inline const char *DepthResolveFs = R"(
#version 330
uniform sampler2DMS depthMs;
out vec4 finalColor;
void main()
{
    gl_FragDepth = texelFetch( depthMs, ivec2( gl_FragCoord.xy ), 0 ).r;
    finalColor = vec4( 0.0 );
}
)";

/** @brief Post: the lamps' picture down to a quarter (four bilinear looks: every texel counts, small lamps too). */
inline const char *DownFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 texel;
void main()
{
    vec3 c = texture( texture0, fragTexCoord + vec2( -1.0, -1.0 ) * texel ).rgb +
             texture( texture0, fragTexCoord + vec2( 1.0, -1.0 ) * texel ).rgb +
             texture( texture0, fragTexCoord + vec2( -1.0, 1.0 ) * texel ).rgb +
             texture( texture0, fragTexCoord + vec2( 1.0, 1.0 ) * texel ).rgb;
    finalColor = vec4( c * 0.25, 1.0 );
}
)";

/**
 * @brief Post: the bloom's source at a quarter: the frame's light above a threshold (soft knee) and the lamps drawn
 *        alone at night, each with its own strength.
 */
inline const char *BrightFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform sampler2D lamps;
uniform vec2 texel;
uniform float threshold;
uniform float brightGain;
uniform float lampGain;
vec3 four( sampler2D t, vec2 uv )
{
    return 0.25 * ( texture( t, uv + vec2( -1.0, -1.0 ) * texel ).rgb + texture( t, uv + vec2( 1.0, -1.0 ) * texel ).rgb +
                    texture( t, uv + vec2( -1.0, 1.0 ) * texel ).rgb + texture( t, uv + vec2( 1.0, 1.0 ) * texel ).rgb );
}
void main()
{
    vec3 c = four( texture0, fragTexCoord );
    float l = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
    const float knee = 0.4;
    float soft = clamp( l - threshold + knee, 0.0, 2.0 * knee );
    soft = soft * soft / ( 4.0 * knee );
    vec3 bright = c * ( max( soft, l - threshold ) / max( l, 1e-4 ) ) * brightGain;
    finalColor = vec4( bright + four( lamps, fragTexCoord ) * lampGain, 1.0 );
}
)";

/** @brief Post: a Gaussian blur in one direction (9 taps). */
inline const char *BlurFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 step;
void main()
{
    const float w[5] = float[]( 0.227, 0.195, 0.122, 0.054, 0.016 );
    vec3 c = texture( texture0, fragTexCoord ).rgb * w[0];
    for ( int i = 1; i < 5; ++i )
        c += ( texture( texture0, fragTexCoord + step * float( i ) ).rgb + texture( texture0, fragTexCoord - step * float( i ) ).rgb ) * w[i];
    finalColor = vec4( c, 1.0 );
}
)";

/**
 * @brief Post: ambient occlusion at half the size, from the frame's depth (texture0): round each pixel a few points
 *        within a radius of about a metre are looked up; those that rise above the pixel's surface hide part of the
 *        sky's light from it. Dark under trees, stands, athletes and sleds and in corners; open snow sees the whole
 *        sky and stays as it is. Out: r the light left (1 none hidden), g the distance (the blur keeps to edges).
 */
inline const char *AoFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 texel;      // a pixel of the depth
uniform vec2 proj;       // the projection's x and y scale
uniform int samples;
uniform float radius;    // metres
// The main view's clip planes (Renderer::begin()).
float linear( float z )
{
    const float n = 0.25, f = 9000.0;
    return 2.0 * n * f / ( f + n - ( z * 2.0 - 1.0 ) * ( f - n ) );
}
vec3 viewPos( vec2 uv )
{
    float d = linear( texture( texture0, uv ).r );
    return vec3( ( uv * 2.0 - 1.0 ) / proj * d, -d );
}
// The same at a pixel of the depth, exactly (a look between two pixels may land on either).
vec3 viewAt( ivec2 px )
{
    vec2 uv = ( vec2( px ) + 0.5 ) * texel;
    float d = linear( texelFetch( texture0, px, 0 ).r );
    return vec3( ( uv * 2.0 - 1.0 ) / proj * d, -d );
}
void main()
{
    ivec2 px0 = ivec2( gl_FragCoord.xy ) * 2;
    vec2 uv = ( vec2( px0 ) + 0.5 ) * texel;
    float z = texelFetch( texture0, px0, 0 ).r;
    if ( z > 0.9999995 ) { finalColor = vec4( 1.0, 9000.0, 0.0, 1.0 ); return; }   // the sky
    vec3 p = viewAt( px0 );
    float d = -p.z;
    // The surface's normal from the neighbours, from the side that continues it (not across an edge).
    vec3 pr = viewAt( px0 + ivec2( 1, 0 ) ), pl = viewAt( px0 - ivec2( 1, 0 ) );
    vec3 pu = viewAt( px0 + ivec2( 0, 1 ) ), pd = viewAt( px0 - ivec2( 0, 1 ) );
    vec3 dx = abs( pr.z - p.z ) < abs( p.z - pl.z ) ? pr - p : p - pl;
    vec3 dy = abs( pu.z - p.z ) < abs( p.z - pd.z ) ? pu - p : p - pd;
    vec3 n = normalize( cross( dx, dy ) );
    // The radius on the screen (in pixels), not too wide close up; far away the pixels are bigger than it.
    float px = min( radius * proj.y / d * 0.5 / texel.y, 70.0 );
    if ( px < 1.5 ) { finalColor = vec4( 1.0, d, 0.0, 1.0 ); return; }
    // Each pixel turns the spiral by its own angle; the blur after makes the noise smooth.
    float turn = 6.2832 * fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( 0.06711056, 0.00583715 ) ) ) );
    float occ = 0.0;
    for ( int i = 0; i < samples; ++i )
    {
        float t = ( float( i ) + 0.5 ) / float( samples );
        float a = float( i ) * 2.39996 + turn;
        vec3 v = viewPos( uv + vec2( cos( a ), sin( a ) ) * ( px * t ) * texel ) - p;
        float l = length( v );
        float fall = clamp( 1.0 - l / ( radius * 1.6 ), 0.0, 1.0 );
        // Only what rises more than about 17 degrees above the surface counts: a gentle bend (the bob channel's
        // round floor, the seams between a piste's strips) is no corner and stays light.
        occ += max( dot( v, n ) / max( l, 1e-4 ) - 0.3, 0.0 ) * fall;
    }
    float ao = 1.0 - 3.0 * occ / float( samples );
    // Fading out far away, where the depth is too coarse for it.
    ao = mix( clamp( ao, 0.0, 1.0 ), 1.0, smoothstep( 90.0, 260.0, d ) );
    finalColor = vec4( ao, d, 0.0, 1.0 );
}
)";

/**
 * @brief Post: the ambient occlusion blurred in one direction, only across pixels at about the same distance: the
 *        noise goes, the edges of the athletes and the trees stay sharp. texture0: r the occlusion, g the distance.
 */
inline const char *AoBlurFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 dir;
uniform int taps;
void main()
{
    vec2 c = texture( texture0, fragTexCoord ).rg;
    float sum = c.r, wsum = 1.0;
    float tol = 0.04 * c.g + 0.08;
    for ( int i = 1; i <= taps; ++i )
    {
        float g = exp( -float( i * i ) / float( taps * taps ) * 1.6 );
        vec2 a = texture( texture0, fragTexCoord + dir * float( i ) ).rg;
        vec2 b = texture( texture0, fragTexCoord - dir * float( i ) ).rg;
        float wa = g * clamp( 1.0 - abs( a.g - c.g ) / tol, 0.0, 1.0 );
        float wb = g * clamp( 1.0 - abs( b.g - c.g ) / tol, 0.0, 1.0 );
        sum += a.r * wa + b.r * wb;
        wsum += wa + wb;
    }
    finalColor = vec4( sum / wsum, c.g, 0.0, 1.0 );
}
)";

/**
 * @brief Post: light shafts at a quarter of the size, a radial blur towards the sun on the screen. The first pass
 *        takes the bright sky round the sun where nothing stands in front of it (the depth is the sky's) and smears
 *        it towards each pixel: trunks, branches, stands and athletes cut dark streaks into the light. A second,
 *        shorter pass over its result smooths the steps.
 */
inline const char *ShaftFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;   // the frame (first pass) or the shafts so far
uniform sampler2D depthTex;   // the frame's depth (first pass)
uniform vec2 sun;             // the sun on the screen (uv; may lie outside it)
uniform float aspect;         // width / height
uniform float reach;          // how much of the way to the sun is looked along
uniform int samples;
uniform int first;
void main()
{
    vec2 uv = fragTexCoord;
    vec2 delta = ( sun - uv ) * ( reach / float( samples ) );
    // The steps between the looks would show as rings round the sun; the second, shorter pass smooths them away.
    vec2 p = uv + delta * 0.5;
    vec3 acc = vec3( 0.0 );
    for ( int i = 0; i < samples; ++i )
    {
        vec2 q = clamp( p, vec2( 0.0 ), vec2( 1.0 ) );
        if ( first == 1 )
        {
            float sky = step( 0.9999995, texture( depthTex, q ).r );
            vec2 dd = ( q - sun ) * vec2( aspect, 1.0 );
            acc += sky * exp( -dot( dd, dd ) * 16.0 ) * max( texture( texture0, q ).rgb - vec3( 0.85 ), vec3( 0.0 ) );
        }
        else
            acc += texture( texture0, q ).rgb;
        p += delta;
    }
    finalColor = vec4( acc / float( samples ), 1.0 );
}
)";

/**
 * @brief Post: the floodlights' light in the falling snow at night, at a quarter: each lamp's glow (the lamps alone,
 *        blurred) carried down the picture in a cone that opens as it falls - the light streaming from the head
 *        through the flakes - and brightest just under the lamp.
 */
inline const char *AirFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;   // the lamps alone, blurred, at a quarter
uniform float aspect;         // width / height
uniform float reach;          // how far down the picture the light falls (share of its height)
uniform int samples;
void main()
{
    vec2 uv = fragTexCoord;
    vec3 acc = vec3( 0.0 );
    for ( int i = 0; i < samples; ++i )
    {
        // The lamp above this pixel: straight up and to both sides as far as the cone has opened by then.
        float t = ( float( i ) + 0.5 ) / float( samples );
        float d = t * reach;
        float side = d * 0.42 / aspect;
        float w = ( 1.0 - t ) * ( 1.0 - t );
        acc += w * ( 0.5 * texture( texture0, uv + vec2( 0.0, d ) ).rgb +
                     0.25 * ( texture( texture0, uv + vec2( side, d ) ).rgb + texture( texture0, uv + vec2( -side, d ) ).rgb ) );
    }
    // (A small lamp blurred over many texels is faint: lifted back to about its glow's strength.)
    finalColor = vec4( ( acc * ( 3.0 / float( samples ) ) + texture( texture0, uv ).rgb * 0.6 ) * 10.0, 1.0 );
}
)";

/**
 * @brief Post: the picture on the screen: smoothed edges (FXAA, the window's multisampling is gone in the render
 *        target), the speed's radial blur towards the edges, the ambient occlusion, the glow, the sun's shafts and
 *        the lens's flare added; then the colour grading of the light and the vignette, and during a cut's
 *        transition the last picture before the cut on the far side of the seam.
 */
inline const char *CompositeFs = R"(
#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform sampler2D bloom;
uniform vec2 texel;
uniform float bloomStrength;
uniform float blurAmount;
uniform float toneMap;
uniform sampler2D depthTex;
uniform float focusDist;
uniform float aperture;
uniform sampler2D aoTex;
uniform float aoOn;
uniform sampler2D shaftTex;
uniform vec4 sunFlare;   // the sun on the screen (uv), the flare's strength, the shafts' strength
uniform vec4 gradeLift;  // added to the dark parts (rgb), the vignette's strength (a)
uniform vec4 gradeGain;  // the bright parts' tint (rgb), the saturation (a)
uniform float gradeContrast;
uniform sampler2D heldTex;   // the last picture before a cut
uniform vec4 wipe;           // the seam at the middle height (share of the width), its lean, on, -
uniform vec4 airGlow;        // the floodlights in the falling snow (shaftTex; night): strength, time (s), width / height, -
float airHash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
// Flakes caught in the floodlight: bright specks drifting down through the lit air, in two layers (the nearer ones
// bigger and quicker), each swaying a little on its way.
float airFlakes( vec2 uv )
{
    float f = 0.0;
    for ( int k = 0; k < 2; ++k )
    {
        float scale = k == 0 ? 34.0 : 64.0;
        vec2  p = vec2( uv.x * airGlow.z, uv.y + airGlow.y * ( k == 0 ? 0.16 : 0.09 ) ) * scale;
        p.x += 0.35 * sin( p.y * 0.4 + airGlow.y * 0.9 + float( k ) * 2.1 );
        vec2  cell = floor( p ) + float( k ) * 31.0;
        float h = airHash( cell );
        vec2  at = vec2( airHash( cell + 3.1 ), airHash( cell + 7.7 ) ) * 0.6 + 0.2;
        float size = k == 0 ? 0.11 : 0.08;
        f += step( 0.5, h ) * ( 0.5 + h ) * smoothstep( size, size * 0.25, length( fract( p ) - at ) );
    }
    return f;
}
// The distance of what a pixel shows (the main view's clip planes 0.25 .. 9000 m).
float linearDepth( vec2 uv )
{
    float z = texture( depthTex, uv ).r * 2.0 - 1.0;
    const float n = 0.25, f = 9000.0;
    return 2.0 * n * f / ( f + n - z * ( f - n ) );
}
// How blurred a distance is, 0 .. 1 of the largest blur.
float coc( float d ) { return clamp( aperture * abs( d - focusDist ) / max( d, 0.01 ), 0.0, 1.0 ); }
// The depth of field as a lens does it: a sample counts where its own blur reaches this pixel; behind this pixel only
// as far as this pixel's blur reaches (a sharp subject keeps its edge, a blurred foreground spreads over it).
vec3 dof( vec2 uv, vec3 sharp )
{
    float d0 = linearDepth( uv ), c0 = coc( d0 );
    float maxPx = 11.0 / ( 720.0 * texel.y );
    vec3  acc = sharp;
    float wsum = 1.0;
    for ( int i = 0; i < 28; ++i )
    {
        float r = sqrt( ( float( i ) + 0.5 ) / 28.0 );
        float a = float( i ) * 2.39996;
        vec2  suv = uv + vec2( cos( a ), sin( a ) ) * r * maxPx * texel;
        float ds = linearDepth( suv ), cs = coc( ds );
        float w = smoothstep( r - 0.15, r, cs ) * ( ds < d0 ? 1.0 : smoothstep( r - 0.15, r, c0 ) );
        acc += texture( texture0, suv ).rgb * w;
        wsum += w;
    }
    return acc / wsum;
}
// The tone curve: unchanged up to 0.8, above it the light rolls off towards white instead of being cut off; very
// bright colours lose their saturation as film does.
vec3 tone( vec3 c )
{
    c *= 1.12;   // a touch more exposure: sunlit snow white again, its gradation kept by the roll-off
    float l = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
    const float k = 0.8;
    float lt = l < k ? l : k + ( 1.0 - k ) * ( 1.0 - exp( -( l - k ) / ( 1.0 - k ) ) );
    c *= lt / max( l, 1e-5 );
    float m = max( c.r, max( c.g, c.b ) );
    if ( m > 1.0 ) c = mix( c / m, vec3( 1.0 ), clamp( ( m - 1.0 ) * 0.6, 0.0, 1.0 ) );
    return c;
}
// The lens's flare: when the sun itself shows (the depth round it is the sky's and it is bright, not behind a cloud),
// a few faint coloured discs along the line from the sun through the picture's middle and a thin halo round it.
vec3 lensFlare( vec2 uv )
{
    vec2 s = sunFlare.xy;
    vec2 e = min( s, 1.0 - s );
    float vis = smoothstep( -0.04, 0.08, min( e.x, e.y ) );
    if ( vis <= 0.0 ) return vec3( 0.0 );
    vec2 sc = clamp( s, vec2( 0.001 ), vec2( 0.999 ) );
    float sky = 0.0;
    for ( int k = 0; k < 5; ++k )
    {
        vec2 o = k == 0 ? vec2( 0.0 ) : vec2( cos( float( k ) * 1.5708 ), sin( float( k ) * 1.5708 ) ) * vec2( 0.012, 0.018 );
        sky += step( 0.9999995, texture( depthTex, clamp( sc + o, vec2( 0.0 ), vec2( 1.0 ) ) ).r );
    }
    vis *= sky * 0.2 * smoothstep( 1.2, 3.0, dot( texture( texture0, sc ).rgb, vec3( 0.2126, 0.7152, 0.0722 ) ) );
    if ( vis <= 0.0 ) return vec3( 0.0 );
    float aspect = texel.y / texel.x;
    vec2 axis = vec2( 0.5 ) - s;
    const float at[5] = float[]( 0.42, 0.78, 1.18, 1.52, 2.05 );
    const float size[5] = float[]( 0.030, 0.065, 0.018, 0.10, 0.045 );
    const vec3 tint[5] = vec3[]( vec3( 0.95, 0.70, 0.40 ), vec3( 0.40, 0.85, 0.55 ), vec3( 0.80, 0.50, 0.95 ),
                                 vec3( 0.35, 0.55, 0.95 ), vec3( 0.95, 0.60, 0.35 ) );
    vec3 f = vec3( 0.0 );
    for ( int k = 0; k < 5; ++k )
    {
        float r = length( ( uv - ( s + axis * at[k] ) ) * vec2( aspect, 1.0 ) );
        // A soft disc, its rim a little brighter, as a lens's iris draws it.
        f += tint[k] * smoothstep( size[k], size[k] * 0.8, r ) * ( 0.55 + 0.45 * smoothstep( size[k] * 0.4, size[k], r ) );
    }
    float rs = length( ( uv - s ) * vec2( aspect, 1.0 ) );
    f += vec3( 0.75, 0.85, 1.0 ) * exp( -pow( ( rs - 0.30 ) / 0.010, 2.0 ) ) * 0.35;
    return f * vis * sunFlare.z;
}
// The grading as a colourist does it on the finished picture: the darks lifted towards a tint, the brights tinted,
// the saturation and the contrast round the middle grey; then the corners a little darker, as an old lens has them.
vec3 grade( vec3 c, vec2 uv )
{
    c = c * gradeGain.rgb + gradeLift.rgb * ( 1.0 - c );
    float l = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
    c = mix( vec3( l ), c, gradeGain.a );
    c = ( c - 0.42 ) * gradeContrast + 0.42;
    float aspect = texel.y / texel.x;
    float d = length( ( uv - 0.5 ) * vec2( aspect, 1.0 ) ) / length( vec2( aspect, 1.0 ) * 0.5 );
    c *= 1.0 - gradeLift.a * smoothstep( 0.45, 1.0, d );
    return clamp( c, 0.0, 1.0 );
}
vec3 fxaa( vec2 uv )
{
    vec3 nw = texture( texture0, uv + vec2( -1.0, -1.0 ) * texel ).rgb;
    vec3 ne = texture( texture0, uv + vec2( 1.0, -1.0 ) * texel ).rgb;
    vec3 sw = texture( texture0, uv + vec2( -1.0, 1.0 ) * texel ).rgb;
    vec3 se = texture( texture0, uv + vec2( 1.0, 1.0 ) * texel ).rgb;
    vec3 m = texture( texture0, uv ).rgb;
    vec3 luma = vec3( 0.299, 0.587, 0.114 );
    float lnw = dot( nw, luma ), lne = dot( ne, luma ), lsw = dot( sw, luma ), lse = dot( se, luma ), lm = dot( m, luma );
    float lmin = min( lm, min( min( lnw, lne ), min( lsw, lse ) ) );
    float lmax = max( lm, max( max( lnw, lne ), max( lsw, lse ) ) );
    vec2 dir = vec2( -( ( lnw + lne ) - ( lsw + lse ) ), ( lnw + lsw ) - ( lne + lse ) );
    float reduce = max( ( lnw + lne + lsw + lse ) * 0.03125, 1.0 / 128.0 );
    float rcp = 1.0 / ( min( abs( dir.x ), abs( dir.y ) ) + reduce );
    dir = clamp( dir * rcp, vec2( -8.0 ), vec2( 8.0 ) ) * texel;
    vec3 a = 0.5 * ( texture( texture0, uv + dir * ( 1.0 / 3.0 - 0.5 ) ).rgb + texture( texture0, uv + dir * ( 2.0 / 3.0 - 0.5 ) ).rgb );
    vec3 b = a * 0.5 + 0.25 * ( texture( texture0, uv - dir * 0.5 ).rgb + texture( texture0, uv + dir * 0.5 ).rgb );
    float lb = dot( b, luma );
    return lb < lmin || lb > lmax ? a : b;
}
void main()
{
    vec2 uv = fragTexCoord;
    vec3 col = fxaa( uv );
    if ( aperture > 0.001 ) col = dof( uv, col );
    if ( blurAmount > 0.001 )
    {
        // Towards the edges the picture smears outward from the middle, the more the faster - and the nearer it is: a
        // tree beside the piste rushes past, the mountain behind it stands still. The looks start at another place in
        // every pixel, so a trunk smears evenly instead of standing there several times.
        float edge = smoothstep( 0.12, 0.55, length( uv - vec2( 0.5 ) ) );
        if ( edge > 0.004 )
        {
            float near = toneMap > 0.5 ? clamp( 45.0 / linearDepth( uv - ( uv - vec2( 0.5 ) ) * blurAmount * 0.05 ), 0.0, 1.0 ) : 1.0;
            vec2  d = ( uv - vec2( 0.5 ) ) * blurAmount * 0.17 * edge * near / 11.0;
            float start = fract( 52.9829189 * fract( dot( gl_FragCoord.xy, vec2( 0.06711056, 0.00583715 ) ) ) );
            vec3  acc = vec3( 0.0 );
            for ( int i = 0; i < 11; ++i ) acc += texture( texture0, uv - d * ( float( i ) + start ) ).rgb;
            col = mix( col, acc / 11.0, smoothstep( 0.004, 0.05, edge ) );
        }
    }
    // The ambient occlusion (half the size, blurred along the surfaces).
    if ( aoOn > 0.5 ) col *= texture( aoTex, uv ).r;
    col += texture( bloom, uv ).rgb * bloomStrength;
    if ( sunFlare.w > 0.0 ) col += texture( shaftTex, uv ).rgb * sunFlare.w;
    if ( airGlow.x > 0.0 ) col += texture( shaftTex, uv ).rgb * airGlow.x * ( 0.30 + 2.2 * airFlakes( uv ) );
    if ( sunFlare.z > 0.0 ) col += lensFlare( uv );
    if ( toneMap > 0.5 ) col = tone( col );
    col = grade( col, uv );
    if ( wipe.z > 0.5 && uv.x > wipe.x + ( uv.y - 0.5 ) * 2.0 * wipe.y ) col = texture( heldTex, uv ).rgb;
    finalColor = vec4( col, 1.0 );
}
)";

}   // namespace coldgold

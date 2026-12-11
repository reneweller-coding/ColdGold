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
uniform float crowdJump;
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
void main()
{
    vec3 p = vertexPosition;
    vec3 nrm = vertexNormal;
    mat4 model = instanced == 1 ? instanceTransform : matModel;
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
        // forest, swinging back and forth on its own beat.
        float bend = up * up * 0.0028 * treeSway.z;
        float phase = foot.x * 0.13 + foot.z * 0.04;
        float gust = 0.5 + 0.5 * sin( time * 0.23 - ( foot.x * treeSway.x + foot.z * treeSway.y ) * 0.012 );
        float swing = sin( time * 1.5 + phase ) * 0.65 + sin( time * 0.61 + phase * 1.7 ) * 0.35;
        sway.xz = treeSway.xy * bend * ( 0.25 + 0.75 * gust ) * ( 0.55 + 0.45 * swing );
        sway.y = -bend * 0.08;
        if ( instanced == 0 ) p += sway;
    }
    if ( mode == 2 )
    {
        // The crowd. uv: (the person's phase, what the vertex belongs to: 0 body, 1 left arm, 2 right arm,
        // 3 flag); uv2: the offset from the shoulder (arms) or from the pole (flags).
        float phase = vertexTexCoord.x;
        float kind = vertexTexCoord.y;
        float style = fract( phase * 3.71 );
        float speed = 6.0 + fract( phase * 5.13 ) * 3.0;
        if ( kind > 0.5 && kind < 2.5 )
        {
            // Arms: hanging and swaying a little; when they cheer, up and waving (or clapping in front).
            float up = style < 0.65 ? 2.55 + 0.35 * sin( time * speed * 0.8 + phase * 3.0 )
                                    : 1.25 + 0.45 * abs( sin( time * speed + phase ) );
            float idle = 0.08 + 0.06 * sin( time * 1.3 + phase * 7.0 );
            float a = mix( idle, up, crowdJump );
            if ( kind > 1.5 ) a = -a;
            vec2 rel = vertexTexCoord2;
            vec2 pivot = p.xy - rel;
            float c = cos( a ), s = sin( a );
            p.xy = pivot + vec2( c * rel.x - s * rel.y, s * rel.x + c * rel.y );
        }
        if ( kind > 2.5 )
            p.z += sin( time * 9.0 + phase + vertexTexCoord2.x * 4.0 ) * 0.16 * vertexTexCoord2.x * ( 0.4 + crowdJump );
        p.y += crowdJump * 0.28 * abs( sin( time * speed + phase ) );
    }
    vec4 wp = model * vec4( p, 1.0 );
    if ( instanced == 1 ) wp.xyz += sway;
    gl_ClipDistance[0] = dot( vec4( wp.xyz, 1.0 ), clipPlane );
    fragPos = wp.xyz;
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
void main()
{
    fragUv2 = vec2( 0.0 );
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
 * mode 0 plain, 1 the landing hill (texture coordinates: distance, lateral -1..1; the lines are drawn here), 2 the
 * crowd, 3 snow-covered terrain, 4 the jumper's body (its suit coloured by the rest pose's position). Compiled once
 * more with TREES for the forests: only that program cuts the trees' cards out (a program that may throw pixels away
 * loses the depth test ahead of its shading, so the rest of the scene does without).
 */
inline const char *LitFs = R"(
#version 330
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
in vec2 fragUv;
in vec2 fragUv2;
in vec3 objPos;
uniform sampler2D texture0;
uniform sampler2D texture1;   // BODY: the start number's bib (SuitDecal.cpp), when colDiffuse.g is off
uniform sampler2D texture2;   // BODY: the snow on the suit, when colDiffuse.b is off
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
uniform float night;
uniform vec4 lampZone;
uniform float lampLevel;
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
uniform vec4 moonLight;        // towards the moon, its light (0 none)
uniform float alpenglow;       // the low sun's pink on the far snow (0 none .. 1)
uniform float treeBake;        // 1: baking the trees' far pictures (their colour, unlit)
uniform float treeCover;       // 1: the trees' edges as coverage (multisampled: alpha to coverage), 0: cut out

// One bilinear look into a shadow map: the four texels round the point compared, their results blended.
float shadowTap( sampler2D map, float texel, vec2 uv, float z )
{
    vec2 t = uv / texel - 0.5;
    vec2 f = fract( t );
    vec2 b = ( floor( t ) + 0.5 ) * texel;
    float s00 = z > texture( map, b ).r ? 0.0 : 1.0;
    float s10 = z > texture( map, b + vec2( texel, 0.0 ) ).r ? 0.0 : 1.0;
    float s01 = z > texture( map, b + vec2( 0.0, texel ) ).r ? 0.0 : 1.0;
    float s11 = z > texture( map, b + vec2( texel ) ).r ? 0.0 : 1.0;
    return mix( mix( s00, s10, f.x ), mix( s01, s11, f.x ), f.y );
}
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
    float a = hash( i ), b = hash( i + vec2( 1.0, 0.0 ) );
    float c = hash( i + vec2( 0.0, 1.0 ) ), d = hash( i + vec2( 1.0, 1.0 ) );
    return mix( mix( a, b, f.x ), mix( c, d, f.x ), f.y );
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
    // The plane is tested from the side the ice is seen from (the bob channel's faces are turned the other way).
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

void main()
{
    if ( mode == 5 )
    {
        // A lamp: its own light.
        finalColor = vec4( fragColor.rgb * colDiffuse.rgb * 1.6, 1.0 );
        return;
    }
    if ( mode == 14 )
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

    if ( mode == 4 )
    {
        // The suit: a two-tone race suit, gloves, boots; the head keeps the body's own texture.
        float y = objPos.y, ax = abs( objPos.x );
        vec3 tex = texture( texture0, fragUv ).rgb;
        // Only the head and the neck keep the skin; the line falls steeply to the sides, so the shoulders are suit.
        if ( y > 1.52 + 0.6 * max( ax - 0.07, 0.0 ) )
            base = tex;
        else if ( ax > 0.64 )
            base = vec3( 0.08, 0.08, 0.09 );
        else if ( y < 0.14 )
            base = vec3( 0.12, 0.12, 0.13 );
        else
        {
            base = suitA;
            if ( y > 1.18 && y < 1.32 ) base = suitB;
            if ( ax > 0.2 && ax < 0.64 && objPos.z > -0.02 ) base = mix( suitA, suitB, 0.6 );
            if ( y < 0.62 && y > 0.14 ) base = suitC;
            if ( abs( y - 0.55 ) < 0.03 ) base = suitB;
            base *= 0.9 + 0.1 * noise( objPos.xy * 60.0 );
        }
        bool skin = y > 1.52 + 0.6 * max( ax - 0.07, 0.0 );
        bool front = objPos.z > -0.02;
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
        float twig = 1.0 - smoothstep( 0.55, 1.0, length( vec2( ( u - cu ) / 0.5, ( abs( v ) - ( hw - 1.8 ) ) / 0.2 ) ) );
        base = mix( base, vec3( 0.10, 0.24, 0.13 ), twig * 0.9 );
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
    float ndl = max( dot( n, sunDir ), 0.0 );
    // Needles and snow scatter the light: a tree's side away from the sun is not black.
    if ( mode == 10 ) ndl = clamp( dot( n, sunDir ) * 0.6 + 0.4, 0.0, 1.0 );
    float sh = 1.0;
    if ( shadowOn > 0.5 && mode != 9 )
    {
        // The shadow map: what lies behind a caster seen from the sun (four bilinear looks, soft edges), fading out
        // at the map's border; weaker at night, when the floodlights come from all sides.
        vec4 lp = lightVP * vec4( fragPos, 1.0 );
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
            vec4 fp = lightVPFar * vec4( fragPos + n * shadowFar.z, 1.0 );
            vec3 f = fp.xyz / fp.w * 0.5 + 0.5;
            if ( f.x > 0.0 && f.x < 1.0 && f.y > 0.0 && f.y < 1.0 && f.z < 1.0 )
            {
                float lit = shadowTap( shadowMapFar, shadowFar.y, f.xy, f.z - 0.00008 );
                vec2 e = min( f.xy, 1.0 - f.xy );
                shade += ( 1.0 - nearW ) * smoothstep( 0.0, 0.12, min( e.x, e.y ) ) * ( 1.0 - lit );
            }
        }
        sh = 1.0 - shade * ( 1.0 - 0.45 * night );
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
    }
    vec3 col = base * ( amb * mix( 1.0, sh, 0.5 ) + sunColor * ndl * sh ) * lamp;
    // The moon's cold light where the floodlights do not reach: the valley's snow faintly blue in the dark.
    if ( moonLight.w > 0.0 ) col += base * vec3( 0.30, 0.38, 0.60 ) * moonLight.w * max( dot( n, moonLight.xyz ), 0.0 );
    if ( mode == 1 || mode == 3 || mode == 6 )
    {
        // Snow in the sun is white (the sky's blue washed out by it), in the shade it keeps the sky's blue.
        float sunny = sh * ndl * ( 1.0 - night ) * clamp( dot( sunColor, vec3( 0.33 ) ) * 1.6, 0.0, 1.0 );
        col = mix( col, vec3( dot( col, vec3( 0.2126, 0.7152, 0.0722 ) ) ), 0.55 * sunny );
        float shade = ( 1.0 - sh ) * ( 1.0 - night ) * clamp( dot( sunColor, vec3( 0.33 ) ) * 1.6, 0.0, 1.0 );
        col *= mix( vec3( 1.0 ), vec3( 0.90, 0.95, 1.05 ), shade );
    }
    // Snow in full sun would burn out to plain white; a sport may take it down so its texture shows.
    if ( mode == 1 || mode == 3 || mode == 6 ) col *= snowExposure;
    if ( mode == 1 || mode == 3 || mode == 6 )
    {
        vec3 v = normalize( camPos - fragPos );
        vec3 h = normalize( v + sunDir );
        float spec = pow( max( dot( n, h ), 0.0 ), 60.0 );
        // Glitter: single crystals that catch the sun at the camera, each from its own angle, so they twinkle as the
        // view moves; with the HDR frame they are bright enough to bloom.
        vec2  cell = floor( fragPos.xz * 18.0 );
        float crystal = step( 0.985, hash( cell ) );
        vec3  facet = normalize( vec3( hash( cell + 3.1 ) - 0.5, 1.2, hash( cell + 7.7 ) - 0.5 ) );
        float sparkle = pow( max( dot( facet, h ), 0.0 ), 400.0 ) * crystal;
        float near = 1.0 - smoothstep( 25.0, 90.0, length( camPos - fragPos ) );
        col += sunColor * ( spec * 0.10 + sparkle * 14.0 * near ) * sh * lamp;
    }
    if ( mode == 4 )
    {
        vec3 v = normalize( camPos - fragPos );
        vec3 h = normalize( v + sunDir );
        col += sunColor * pow( max( dot( n, h ), 0.0 ), 30.0 ) * 0.25;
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
    float depthFog = dist * fogDensity;
    if ( fogBank.z > 0.0 && mode != 5 )
    {
        // Fog lying in the valley: thick at its floor, thinning out upwards; the way through it summed along the
        // view (its density falls off exponentially with height), in slowly drifting banks.
        float H = fogBank.y;
        float yc = camPos.y - fogBank.x, yf = fragPos.y - fogBank.x;
        float dy = yf - yc;
        float ec = exp( -max( yc, 0.0 ) / H ), ef = exp( -max( yf, 0.0 ) / H );
        float along = abs( dy ) > 0.05 ? H * ( ec - ef ) / dy : ec;
        float banks = 0.55 + 0.45 * noise( fragPos.xz * 0.012 + vec2( fogBank.w, fogBank.w * 0.4 ) );
        depthFog += fogBank.z * dist * max( along, 0.0 ) * banks;
    }
    float f = 1.0 - exp( -depthFog );
    col = mix( col, fogColor, clamp( f, 0.0, 1.0 ) );
    // (A tree's vertex alpha says what the vertex is; the tree's own is its cover.)
    finalColor = vec4( col, mode == 10 ? treeAlpha * colDiffuse.a : fragColor.a * colDiffuse.a );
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
        cloud = mix( cloud, horizon * 0.95, clouds * 0.6 );
        cloud = mix( cloud, zenith * 1.5, night );
        col = mix( col, cloud, c * ( 0.65 + 0.3 * clouds ) * smoothstep( 0.06, 0.30, d.y ) * ( 1.0 - 0.7 * night ) );
    }
    col = mix( col, fogColor, 1.0 - smoothstep( -0.02, 0.10, d.y ) );
    finalColor = vec4( col, 1.0 );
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
 * @brief Post: the picture on the screen: smoothed edges (FXAA, the window's multisampling is gone in the render
 *        target), the speed's radial blur towards the edges, the ambient occlusion, the glow, the sun's shafts and
 *        the lens's flare added.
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
        // Towards the edges the picture smears outward from the middle, the more the faster.
        vec2 d = ( uv - vec2( 0.5 ) ) * blurAmount * 0.03;
        float edge = smoothstep( 0.12, 0.55, length( uv - vec2( 0.5 ) ) );
        vec3 acc = col;
        for ( int i = 1; i < 8; ++i ) acc += texture( texture0, uv - d * float( i ) ).rgb;
        col = mix( col, acc / 8.0, edge );
    }
    // The ambient occlusion (half the size, blurred along the surfaces).
    if ( aoOn > 0.5 ) col *= texture( aoTex, uv ).r;
    col += texture( bloom, uv ).rgb * bloomStrength;
    if ( sunFlare.w > 0.0 ) col += texture( shaftTex, uv ).rgb * sunFlare.w;
    if ( sunFlare.z > 0.0 ) col += lensFlare( uv );
    if ( toneMap > 0.5 ) col = tone( col );
    finalColor = vec4( col, 1.0 );
}
)";

}   // namespace coldgold

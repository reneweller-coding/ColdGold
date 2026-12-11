/**
 * @file CrowdShaders.h
 * @brief The crowd's vertex stages (instanced; their fragments are the lit shader's FAN and IMPOSTOR modes) and the
 *        pictures' depth for the shadow map.
 * @author Rene Weller
 */
#pragma once

namespace coldgold
{

/**
 * @brief Bodies, instanced: each spectator's bones read from the baked texture at its clip's row (the hardware
 *        blends between two frames), a clip fading out blended in; the things it does not carry folded away; the
 *        flag's cloth fluttering. The instance's looks go to the fragments unchanged (flat).
 */
inline const char *CrowdVs = R"(
#version 330
layout( location = 0 ) in vec3 vertexPosition;
layout( location = 1 ) in vec2 vertexTexCoord;
layout( location = 2 ) in vec3 vertexNormal;
layout( location = 3 ) in vec4 vertexBones;
layout( location = 4 ) in vec4 vertexWeights;
layout( location = 5 ) in vec2 vertexPart;     // what it belongs to (CrowdPartE); the body: how far the clothes
                                               // stand off it (m), a cloth: how far along (0 .. 1)
layout( location = 10 ) in vec4 instPlace;     // feet, facing
layout( location = 11 ) in vec4 instAnim;      // row, row fading out, its share, scale
layout( location = 12 ) in vec4 instLookA;
layout( location = 13 ) in vec4 instLookB;
uniform mat4 viewProj;
uniform sampler2D boneTex;
uniform vec2 boneTexSize;
uniform vec4 flagCells;    // the flag atlas: columns, rows, a scarf pattern's row offset (cells), 0
uniform float time;
uniform vec4 clipPlane;
out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
out vec2 fragUv;
out vec2 fragUv2;
out vec3 objPos;
flat out vec4 fanA;
flat out vec4 fanB;

mat4 bone( float row, float id )
{
    float v = ( row + 0.5 ) / boneTexSize.y;
    float u = ( id * 3.0 + 0.5 ) / boneTexSize.x, du = 1.0 / boneTexSize.x;
    vec4 r0 = texture( boneTex, vec2( u, v ) );
    vec4 r1 = texture( boneTex, vec2( u + du, v ) );
    vec4 r2 = texture( boneTex, vec2( u + 2.0 * du, v ) );
    return transpose( mat4( r0, r1, r2, vec4( 0.0, 0.0, 0.0, 1.0 ) ) );
}

mat4 skinAt( float row )
{
    return bone( row, vertexBones.x ) * vertexWeights.x + bone( row, vertexBones.y ) * vertexWeights.y +
           bone( row, vertexBones.z ) * vertexWeights.z + bone( row, vertexBones.w ) * vertexWeights.w;
}

void main()
{
    int part = int( vertexPart.x + 0.5 );
    int style = int( instLookB.y + 0.5 );
    int hat = style & 3, item = ( style >> 3 ) & 7;
    bool shown = part == 0 || ( part == 1 && hat > 0 ) || ( part == 2 && hat == 1 ) || ( part == 3 && ( style & 4 ) != 0 ) ||
                 ( ( part == 4 || part == 5 ) && item == 1 ) || ( part == 6 && item == 2 ) || ( part == 7 && item == 3 ) ||
                 ( part == 8 && item == 4 );
    if ( !shown )
    {
        gl_Position = vec4( 2.0, 2.0, 2.0, 1.0 );
        return;
    }
    mat4 skin = skinAt( instAnim.x );
    if ( instAnim.z > 0.001 ) skin = skin * ( 1.0 - instAnim.z ) + skinAt( instAnim.y ) * instAnim.z;
    // The clothes' padding, thicker on a stouter one.
    vec3 bind = part == 0 ? vertexPosition + vertexNormal * ( vertexPart.y * instLookB.z ) : vertexPosition;
    vec4 p = skin * vec4( bind, 1.0 );
    vec3 n = normalize( mat3( skin ) * vertexNormal );
    if ( part == 5 && vertexPart.y > 0.0 )
    {
        // The flag's cloth flutters, the more the further from the pole.
        float w = time * 8.0 + fract( instPlace.x * 0.37 + instPlace.z * 0.71 ) * 6.2832 - vertexPart.y * 5.0;
        p.xyz += n * ( sin( w ) * 0.07 + sin( w * 1.7 + 1.3 ) * 0.03 ) * vertexPart.y;
    }
    float c = cos( instPlace.w ), s = sin( instPlace.w );
    mat3 turn = mat3( c, 0.0, -s, 0.0, 1.0, 0.0, s, 0.0, c );
    vec3 wp = instPlace.xyz + turn * ( p.xyz * instAnim.w );
    fragPos = wp;
    gl_ClipDistance[0] = dot( vec4( wp, 1.0 ), clipPlane );
    fragNormal = turn * n;
    objPos = vertexPosition;
    fragColor = vec4( 1.0 );
    fragUv = vertexTexCoord;
    if ( part == 5 || part == 6 || part == 7 )
    {
        // Flags and banners show the nation's flag, the held scarf its pattern: a cell of the flag atlas.
        float nation = float( ( style >> 10 ) & 15 );
        float row = floor( nation / flagCells.x ) + ( part == 7 ? flagCells.z : 0.0 );
        fragUv = ( vec2( mod( nation, flagCells.x ), row ) + clamp( vertexTexCoord, 0.02, 0.98 ) ) / flagCells.xy;
    }
    fragUv2 = vec2( 0.0 );
    fanA = instLookA;
    fanB = vec4( instLookB.x, instLookB.y, vertexPart.x, instLookB.w );
    gl_Position = viewProj * vec4( wp, 1.0 );
}
)";

/**
 * @brief Pictures, instanced: a quad standing on the feet, turned to the eye about the vertical; the side it is seen
 *        from and the clip's frame choose the atlas's cell, in both rings (seen from a little below and from above),
 *        blended by the height the eye looks from.
 */
inline const char *ImpostorVs = R"(
#version 330
layout( location = 0 ) in vec3 vertexPosition;   // x -0.5 .. 0.5 across, y 0 .. 1 up
layout( location = 10 ) in vec4 instPlace;
layout( location = 11 ) in vec4 instAnim;        // the frame, 0, 0, scale
layout( location = 12 ) in vec4 instLookA;
layout( location = 13 ) in vec4 instLookB;
uniform mat4 viewProj;
uniform vec3 camPos;
uniform vec3 eyeDir;       // the shadow map's: towards the sun (else zero: towards camPos)
uniform vec4 cellSize;     // width, height, lower edge below the feet (m), sides
uniform vec4 rings;        // the rings' elevations (rad): low, high; how many
uniform vec2 atlasCells;   // columns, rows
uniform vec4 flagCells;    // the flag atlas (as CrowdVs)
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
    vec3 base = instPlace.xyz;
    vec2 to = dot( eyeDir, eyeDir ) > 0.0 ? eyeDir.xz : camPos.xz - base.xz;
    to = length( to ) > 1e-4 ? normalize( to ) : vec2( 0.0, 1.0 );
    // The side: the eye's direction in the spectator's own frame (0 seen from the front).
    float c = cos( instPlace.w ), s = sin( instPlace.w );
    vec2 local = vec2( c * to.x - s * to.y, s * to.x + c * to.y );
    float side = mod( floor( atan( local.x, local.y ) / 6.28319 * cellSize.w + 0.5 ), cellSize.w );
    vec3 right = vec3( to.y, 0.0, -to.x );
    float scale = instAnim.w;
    vec3 wp = base + right * ( vertexPosition.x * cellSize.x * scale ) +
              vec3( 0.0, ( cellSize.z + vertexPosition.y * cellSize.y ) * scale, 0.0 );
    // The eye's elevation over the chest: which ring, or between the two.
    vec3  chest = base + vec3( 0.0, 1.1 * scale, 0.0 );
    vec3  eye = dot( eyeDir, eyeDir ) > 0.0 ? eyeDir : camPos - chest;
    float elevation = atan( eye.y, length( eye.xz ) );
    float high = clamp( ( elevation - rings.x ) / ( rings.y - rings.x ), 0.0, 1.0 );
    vec2  corner = vec2( vertexPosition.x + 0.5, vertexPosition.y );   // the feet at the cell's lower edge
    float cell = ( instAnim.x * rings.z ) * cellSize.w + side;
    vec2  at = vec2( mod( cell, atlasCells.x ), floor( cell / atlasCells.x ) );
    fragUv = ( at + corner ) / atlasCells;
    cell += cellSize.w;
    at = vec2( mod( cell, atlasCells.x ), floor( cell / atlasCells.x ) );
    objPos = vec3( ( at + corner ) / atlasCells, high );
    // The picture's normals are in the spectator's own frame; the fragments turn them by its facing.
    fragUv2 = vec2( c, s );
    fragPos = wp;
    gl_ClipDistance[0] = dot( vec4( wp, 1.0 ), clipPlane );
    fragNormal = vec3( to.x, 0.0, to.y );
    // The cloth's cell in the flag atlas: the nation's flag, or its scarf pattern for a held scarf.
    int   style = int( instLookB.y + 0.5 );
    float nation = float( ( style >> 10 ) & 15 );
    float row = floor( nation / flagCells.x ) + ( ( ( style >> 3 ) & 7 ) == 3 ? flagCells.z : 0.0 );
    fragColor = vec4( vec2( mod( nation, flagCells.x ), row ) / flagCells.xy, 1.0 / flagCells.xy );
    fanA = instLookA;
    fanB = vec4( instLookB.x, instLookB.y, 0.0, instLookB.w );
    gl_Position = viewProj * vec4( wp, 1.0 );
}
)";

/** @brief The pictures into the shadow map: their outline only (seen from the sun: the ring it lies nearer). */
inline const char *ImpostorDepthFs = R"(
#version 330
in vec2 fragUv;
in vec3 objPos;
uniform sampler2D texture0;
out vec4 finalColor;
void main()
{
    if ( texture( texture0, objPos.z > 0.5 ? objPos.xy : fragUv ).a < 0.5 ) discard;
    finalColor = vec4( 1.0 );
}
)";

}   // namespace coldgold

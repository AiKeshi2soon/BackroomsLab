#version 330 core
out vec4 FragColor;

in vec3 vPos;
in vec3 vNormal;
in float vMat;

uniform vec3  uCamPos;
uniform float uTime;
uniform vec2  uScreenSize;

#define MAX_LIGHTS 24
uniform int   uLightCount;
uniform vec3  uLightPos[MAX_LIGHTS];
uniform vec3  uLightCol[MAX_LIGHTS];
uniform float uLightFlicker[MAX_LIGHTS];

#define MAX_FIXTURES 24
uniform int   uFixtureCount;
uniform vec2  uFixturePos[MAX_FIXTURES];     // XZ of ceiling fixtures
uniform float uFixtureFlicker[MAX_FIXTURES];

#define MAX_STAINS 12
uniform int   uStainCount;
uniform vec2  uStainPos[MAX_STAINS];

uniform vec3  uFogColor;
uniform float uFogDensity;

// ---------------------------------------------------------------- hash / noise

float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash12(i);
    float b = hash12(i + vec2(1.0, 0.0));
    float c = hash12(i + vec2(0.0, 1.0));
    float d = hash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

// ---------------------------------------------------------------- procedural materials

// Backrooms-style wallpaper: horizontal two-tone stripes + grime + faint stains
vec3 matWallpaper(vec3 p)
{
    float stripe = step(0.5, fract(p.y * 0.9));       // two-tone bands
    vec3 col = mix(vec3(0.655, 0.596, 0.302),         // A: dry yellow
                   vec3(0.565, 0.502, 0.243),         // B: darker yellow
                   stripe);
    float grime = valueNoise(p.xz * 0.9) * 0.10 + valueNoise(p.xz * 3.1) * 0.05;
    float damp  = smoothstep(0.72, 0.95, valueNoise(p.xz * 0.23 + 7.3));
    col -= grime;
    col *= 1.0 - damp * 0.22;                          // damp patches near baseboards
    return col;
}

// Old office carpet: dark mustard mottle + mold stains near dead ends
vec3 matCarpet(vec3 p)
{
    vec3 base = vec3(0.286, 0.259, 0.157);
    float m = valueNoise(p.xz * 0.55) * 0.5 + valueNoise(p.xz * 2.7) * 0.3 + valueNoise(p.xz * 8.0) * 0.2;
    base *= 0.82 + 0.36 * m;

    // mold stains
    for (int i = 0; i < MAX_STAINS; ++i)
    {
        if (i >= uStainCount) break;
        float d = length(p.xz - uStainPos[i]);
        float s = smoothstep(1.6, 0.1, d);
        base = mix(base, base * vec3(0.42, 0.50, 0.40), s * 0.55);
    }
    return base;
}

// Ceiling: off-white tiles with thin grid lines + accumulated dirt
vec3 matCeiling(vec3 p)
{
    vec3 col = vec3(0.745, 0.735, 0.672);
    float gy = abs(fract(p.z / 1.25) - 0.5);
    float gx = abs(fract(p.x / 1.25) - 0.5);
    float line = smoothstep(0.495, 0.5, max(gy, gx));
    col = mix(vec3(0.55, 0.54, 0.49), col, line);
    col -= valueNoise(p.xz * 1.7) * 0.05;
    return col;
}

// Fluorescent panel: find nearest fixture, use its flicker value
vec3 matFixture(vec3 p)
{
    float best = 1e9;
    float flick = 1.0;
    for (int i = 0; i < MAX_FIXTURES; ++i)
    {
        if (i >= uFixtureCount) break;
        float d = length(p.xz - uFixturePos[i]);
        if (d < best) { best = d; flick = uFixtureFlicker[i]; }
    }
    return vec3(1.0, 0.98, 0.88) * flick;
}

// ---------------------------------------------------------------- main

void main()
{
    vec3 N = normalize(vNormal);
    vec3 albedo;
    float specPower  = 16.0;
    float specAmount = 0.25;
    float emissive   = 0.0;
    bool  unlit      = false;

    if      (vMat < 0.5) { albedo = matWallpaper(vPos); }                     // 0 wall
    else if (vMat < 1.5) { albedo = matCarpet(vPos);     specAmount = 0.06; } // 1 floor
    else if (vMat < 2.5) { albedo = matCeiling(vPos);    specAmount = 0.10; } // 2 ceiling
    else if (vMat < 3.5) { albedo = matFixture(vPos);    emissive = 1.0; unlit = true; } // 3 fixture
    else if (vMat < 4.5) { albedo = vec3(0.29, 0.23, 0.17); specAmount = 0.15; } // 4 furniture
    else if (vMat < 5.5) { albedo = vec3(0.045, 0.050, 0.065); unlit = true; } // 5 silhouette figure (dark blue-grey)
    else if (vMat < 6.5) { albedo = vec3(0.165, 0.160, 0.155); specAmount = 0.30; } // 6 monitor bezel
    else                 { albedo = vec3(0.11, 0.31, 0.20); emissive = 0.85; unlit = true; } // 7 CRT screen

    vec3 color = albedo;

    if (!unlit)
    {
        // ambient: barely-lit backrooms gloom
        vec3 ambient = albedo * 0.11;

        vec3 V = normalize(uCamPos - vPos);
        vec3 lo = vec3(0.0);

        for (int i = 0; i < MAX_LIGHTS; ++i)
        {
            if (i >= uLightCount) break;
            vec3  L   = uLightPos[i] - vPos;
            float d   = length(L);
            if (d > 17.0) continue;
            L /= max(d, 1e-4);
            float atten = 1.0 / (1.0 + 0.09 * d + 0.032 * d * d);  // distance falloff
            vec3 li = uLightCol[i] * atten * uLightFlicker[i];

            float diff = max(dot(N, L), 0.0);
            vec3 H = normalize(L + V);
            float spec = pow(max(dot(N, H), 0.0), specPower) * specAmount;

            lo += li * (diff + spec);
        }

        color = ambient + albedo * lo;
    }

    color += albedo * emissive * 1.15;

    // exponential fog
    float dist = length(uCamPos - vPos);
    float fogF = 1.0 - exp(-uFogDensity * dist);
    color = mix(color, uFogColor, clamp(fogF, 0.0, 1.0));

    // film grain (very subtle, avoids banding too)
    float grain = hash12(gl_FragCoord.xy + fract(uTime) * vec2(61.7, 37.1)) - 0.5;
    color += grain * 0.030;

    // vignette
    vec2 uv = gl_FragCoord.xy / uScreenSize;
    float vig = smoothstep(0.78, 0.30, distance(uv, vec2(0.5)));
    color *= mix(1.0, 0.80, vig);

    FragColor = vec4(color, 1.0);
}

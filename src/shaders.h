#pragma once

static const char* FULLSCREEN_VERT_SHADER = R"GLSL(
#version 330 core
out vec2 vUV;
void main() {
    vec2 pos[3] = vec2[](
        vec2(-1.0, -1.0),
        vec2( 3.0, -1.0),
        vec2(-1.0,  3.0)
    );
    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
    vUV = pos[gl_VertexID] * 0.5 + 0.5;
}
)GLSL";

static const char* EYE_FRAG_SHADER = R"GLSL(
#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform vec2  uResolution;
uniform float uTime;
uniform vec2  uLook;
uniform float uBlink;
uniform float uSquint;
uniform float uPupilDilation;
uniform float uAlert;
uniform float uPreset;

float hash21(vec2 p) {
    p = fract(p * vec2(234.34, 435.345));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(0.80, 0.60, -0.60, 0.80);
    for (int i = 0; i < 4; ++i) {
        v += a * noise2(p);
        p = rot * p * 2.03 + vec2(17.1, 31.7);
        a *= 0.5;
    }
    return v;
}

mat2 rot2(float a) {
    float c = cos(a), s = sin(a);
    return mat2(c, s, -s, c);
}

void getEyelidCurves(float x, float lookY, float blink, float squint, out float upperY, out float lowerY) {
    float halfW = 1.12;
    float nx = clamp(x / halfW, -1.0, 1.0);
    float arch = max(0.0, 1.0 - nx * nx);

    float baseUpper = 0.56 * pow(arch, 0.64) + 0.045 * sin((nx + 0.30) * 2.1) * arch;
    float baseLower = -0.47 * pow(arch, 0.72) - 0.030 * sin((nx - 0.25) * 2.3) * arch;

    float medial = exp(-pow((nx - 0.86) * 5.0, 2.0));
    baseLower -= medial * 0.055;
    baseUpper -= medial * 0.025;

    float gazeLift = (lookY >= 0.0) ? (lookY * 0.08) : (lookY * 0.24);
    float openUpper = baseUpper + gazeLift * arch - squint * 0.20 * arch;
    float openLower = baseLower + max(0.0, lookY) * 0.06 * arch + squint * 0.16 * arch;

    float closeLine = -0.10 * pow(arch, 0.85) - 0.03 * nx;

    float b = clamp(blink, 0.0, 1.0);
    float bSmooth = b * b * (3.0 - 2.0 * b);
    upperY = mix(openUpper, closeLine, bSmooth);
    lowerY = mix(openLower, closeLine, bSmooth * 0.85);
}

vec4 shadeEyeball(vec3 N, vec3 viewDir, vec2 look, float pupilDil, float alert, float time, out float isPupil) {
    isPupil = 0.0;

    float yaw   = look.x * 0.84;
    float pitch = look.y * 0.82;

    vec3 eyeN = N;
    eyeN.xz = rot2(yaw) * eyeN.xz;
    eyeN.yz = rot2(pitch) * eyeN.yz;

    float r = length(eyeN.xy);
    float theta = atan(eyeN.y, eyeN.x);

    float hippus = sin(time * 2.0) * 0.005 + sin(time * 0.78 + 1.1) * 0.004;
    float pupilR = mix(0.24, 0.35, clamp(pupilDil, 0.0, 1.0)) + hippus;
    float irisR  = 0.72;

    float pupilEdgeNoise = (noise2(vec2(theta * 5.5, time * 0.25)) - 0.5) * 0.010;
    float effPupilR = pupilR + pupilEdgeNoise;

    if (eyeN.z > 0.0 && r < effPupilR) {
        isPupil = 1.0;
        return vec4(0.0, 0.0, 0.0, 1.0);
    }

    vec3 lightDir = normalize(vec3(-0.18, 0.32, 0.93));
    float NdotL = max(dot(N, lightDir), 0.0);
    float diffuse = 0.36 + 0.72 * pow(NdotL, 0.72);
    vec3 H = normalize(lightDir + viewDir);
    float spec = pow(max(dot(N, H), 0.0), 44.0);

    vec3 boneWhite   = vec3(0.98, 0.97, 0.97);
    vec3 crimsonMain = vec3(0.92, 0.16, 0.19);
    vec3 crimsonDeep = vec3(0.68, 0.09, 0.12);

    if (uPreset > 0.5 && uPreset < 1.5) {
        crimsonMain = vec3(1.00, 0.12, 0.15);
        crimsonDeep = vec3(0.78, 0.05, 0.08);
    } else if (uPreset >= 1.5 && uPreset < 2.5) {
        boneWhite   = vec3(0.91, 0.95, 1.00);
        crimsonMain = vec3(0.86, 0.13, 0.20);
    }

    if (eyeN.z > 0.0 && r < irisR) {
        float t = clamp((r - effPupilR) / (irisR - effPupilR), 0.0, 1.0);

        float warp = (fbm(vec2(cos(theta) * 2.1 + 1.7, sin(theta) * 2.1 + t * 1.6)) - 0.5) * 0.42;
        float angle = theta + warp * (0.28 + 0.40 * t);

        float majorSpokes = sin(angle * 15.0 + sin(angle * 4.0 + 0.7) * 0.50);
        float subSpokes   = sin(angle * 29.0 - warp * 2.4 + t * 1.6);
        float fineFibers  = noise2(vec2(angle * 22.0, t * 5.0 - time * 0.04));

        float horizLobe = exp(-pow(sin(theta) * 2.8, 2.0)) * smoothstep(0.18, 0.82, t) * 0.30;
        float patchNoise = fbm(vec2(cos(theta * 2.0) * 1.6 + 2.5, sin(theta * 2.0) * 1.6 + t * 2.2));

        float spokeField = majorSpokes * 0.78 + subSpokes * 0.18 + (fineFibers - 0.5) * 0.28 + horizLobe + (patchNoise - 0.50) * 0.36;
        float redMask = smoothstep(-0.02 - alert * 0.18, 0.15 - alert * 0.10, spokeField);

        float collarette = exp(-pow((t - 0.24 + (fineFibers - 0.5) * 0.05) * 15.0, 2.0));
        redMask = clamp(redMask + collarette * 0.22 * (1.0 - redMask), 0.0, 1.0);

        vec3 redCol   = mix(crimsonDeep, crimsonMain, clamp(0.60 + 0.40 * fineFibers + alert * 0.25, 0.0, 1.0));
        vec3 whiteCol = mix(vec3(0.88, 0.87, 0.87), boneWhite, clamp(0.65 + 0.35 * fineFibers, 0.0, 1.0));
        vec3 irisCol  = mix(whiteCol, redCol, redMask);

        float fiberMod = 0.88 + 0.18 * fineFibers;
        float limbus = smoothstep(0.88, 1.0, t);
        irisCol *= fiberMod * mix(0.82, 1.0, smoothstep(0.0, 0.08, t));
        irisCol = mix(irisCol, mix(crimsonDeep * 0.72, vec3(0.45, 0.12, 0.13), 0.45), limbus * 0.55);

        float irisLight = clamp(diffuse * 1.15, 0.38, 1.18);
        irisCol *= irisLight;
        irisCol += boneWhite * spec * 0.38;

        float edgeBlend = smoothstep(irisR - 0.02, irisR, r);
        irisCol = mix(irisCol, boneWhite * clamp(diffuse * 1.08, 0.32, 1.08), edgeBlend * 0.65);

        return vec4(irisCol, 0.85);
    }

    float sphereCurve = pow(max(N.z, 0.0), 0.52);
    float scleraLum = clamp((0.26 + 0.90 * NdotL) * mix(0.42, 1.12, sphereCurve), 0.10, 1.10);
    vec3 scleraCol = boneWhite * scleraLum;

    float distIris = max(0.0, r - irisR);
    float veinAng = theta + fbm(vec2(theta * 3.5, distIris * 8.0)) * 0.55;
    float veinWave = abs(sin(veinAng * 12.0 + distIris * 15.0));
    float veinMask = smoothstep(0.09, 0.015, veinWave) * smoothstep(0.03, 0.22, distIris) *
                     smoothstep(0.46, 0.74, fbm(vec2(theta * 4.5 + 1.8, distIris * 6.0)));
    scleraCol = mix(scleraCol, crimsonMain * (0.80 + 0.25 * scleraLum), clamp(veinMask * (0.25 + 0.55 * alert), 0.0, 0.80));
    scleraCol += boneWhite * spec * 0.20;

    return vec4(scleraCol, 0.50);
}

vec3 shadeOrbitalSurround(vec2 p, vec2 look, float blink, float squint, float alert, float time,
                          float upperY, float lowerY, float distToAperture) {
    vec3 boneWhite   = vec3(0.95, 0.94, 0.94);
    vec3 crimsonMain = vec3(0.88, 0.16, 0.19);
    vec3 crimsonDark = vec3(0.55, 0.09, 0.12);

    float slowT = time * 0.14;

    float nMacro = fbm(p * 2.8 + vec2(0.0, slowT * 0.20));
    float nMid   = fbm(p * 6.8 - vec2(slowT * 0.15, slowT * 0.10));
    float nFine  = noise2(p * 17.0 + vec2(slowT * 0.3, -slowT * 0.25));
    float organicMask = nMacro * 0.58 + nMid * 0.42;

    float intensity = 0.0;
    float redTint = 0.0;

    float rimTight = exp(-pow(distToAperture * 22.0, 2.0)) * smoothstep(1.12, 0.30, abs(p.x));
    float rimNoise = smoothstep(0.28, 0.72, organicMask);
    intensity += rimTight * (0.52 + 0.48 * rimNoise);
    redTint += rimTight * (0.38 + 0.32 * (1.0 - rimNoise));

    float creaseDist = abs(p.y - (upperY + 0.10));
    float upperCrease = exp(-pow(creaseDist * 18.0, 2.0)) * smoothstep(0.92, 0.18, abs(p.x));
    intensity += upperCrease * 0.48 * smoothstep(0.34, 0.72, nMid);
    redTint += upperCrease * 0.52;

    vec2 rightBridge = p - vec2(1.06, -0.04);
    float rightContour = exp(-dot(rightBridge * vec2(3.6, 2.3), rightBridge * vec2(3.6, 2.3)));
    vec2 rightWisp = p - vec2(1.34, 0.08);
    float wisp = exp(-dot(rightWisp * vec2(4.5, 4.8), rightWisp * vec2(4.5, 4.8)));
    float rightLit = (rightContour * 0.92 + wisp * 0.68) * smoothstep(0.36, 0.70, organicMask);
    intensity += rightLit * 0.98;
    redTint += rightLit * (0.28 + 0.35 * nFine);

    vec2 leftFold = p - vec2(-1.02, 0.02);
    float leftContour = exp(-dot(leftFold * vec2(4.4, 2.6), leftFold * vec2(4.4, 2.6))) * smoothstep(0.38, 0.72, organicMask);
    intensity += leftContour * 0.82;
    redTint += leftContour * 0.50;

    vec2 cheekCenter = p - vec2(-1.12, -0.64);
    float cheekZone = exp(-dot(cheekCenter * vec2(1.45, 2.35), cheekCenter * vec2(1.45, 2.35)));
    float lowerBand = smoothstep(-0.34, -0.62, p.y) * smoothstep(-0.92, -0.68, p.y) *
                      smoothstep(1.35, -0.20, p.x);
    float cheekShape = max(cheekZone * 1.05, lowerBand * 0.72);
    float carve = smoothstep(0.32, 0.66, nMid * 0.70 + nFine * 0.30);
    float islands = smoothstep(0.45, 0.72, cheekShape * 0.58 + organicMask * 0.68 + (nFine - 0.5) * 0.18) * carve;
    intensity += islands * (0.95 * cheekShape + 0.22);
    redTint += islands * (0.28 + 0.44 * (1.0 - nMacro));

    vec2 browHintPos = p - vec2(-1.26, 0.78);
    float browHint = exp(-dot(browHintPos * vec2(2.6, 3.6), browHintPos * vec2(2.6, 3.6))) * smoothstep(0.48, 0.76, organicMask);
    intensity += browHint * 0.75;
    redTint += browHint * 0.45;

    float voidDist = length(p * vec2(0.68, 0.95));
    float voidMask = smoothstep(0.75, 1.15, voidDist);
    float speckField = noise2(p * 9.5 + vec2(sin(slowT * 0.4) * 0.35, slowT * 0.25)) *
                       noise2(p * 21.0 - vec2(slowT * 0.18, 0.0));
    float specks = smoothstep(0.55, 0.67, speckField) * voidMask;
    intensity += specks * 0.85;
    redTint += specks * 0.35;

    float bottomHudClear = smoothstep(-0.94, -0.78, p.y);
    intensity *= bottomHudClear;

    intensity = smoothstep(0.18, 0.84, intensity);
    redTint = clamp(redTint * (0.68 + 0.40 * alert) + (1.0 - intensity) * 0.28, 0.0, 1.0);

    vec3 redShade = mix(crimsonDark, crimsonMain, clamp(intensity * 1.15, 0.0, 1.0));
    vec3 col = mix(boneWhite, redShade, smoothstep(0.32, 0.76, redTint));
    return col * intensity;
}

void main() {
    vec2 uv = vUV;
    float aspect = uResolution.x / max(uResolution.y, 1.0);

    vec2 p = (uv - vec2(0.5, 0.54)) * 2.0;
    p.x *= aspect;

    float fitScale = mix(1.0, 1.55 / max(aspect, 0.65), step(aspect, 1.55));
    p *= fitScale;

    vec2 breathOffset = vec2(sin(uTime * 0.42) * 0.005, cos(uTime * 0.65) * 0.007);
    vec2 pe = p + breathOffset;

    vec3 ro = vec3(0.0, 0.0, 2.55);
    vec3 rd = normalize(vec3(pe * 0.82, -1.68));
    vec3 sphereCenter = vec3(0.0, 0.0, 0.0);
    float sphereRadius = 0.90;

    vec3 oc = ro - sphereCenter;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - sphereRadius * sphereRadius;
    float disc = b * b - c;

    float upperY, lowerY;
    getEyelidCurves(pe.x, uLook.y, uBlink, uSquint, upperY, lowerY);

    float dUpper = upperY - pe.y;
    float dLower = pe.y - lowerY;
    float apertureSigned = min(dUpper, dLower);
    float cornerLimit = 1.12 - abs(pe.x);
    apertureSigned = min(apertureSigned, cornerLimit * 1.15);

    float insideEye = smoothstep(-0.012, 0.018, apertureSigned);

    vec3 finalCol = vec3(0.0);
    float metaPupil = 0.0;

    if (disc > 0.0 && insideEye > 0.001) {
        float tHit = -b - sqrt(disc);
        vec3 hitPos = ro + rd * tHit;
        vec3 N = normalize(hitPos - sphereCenter);
        vec3 viewDir = -rd;

        float isPupil = 0.0;
        vec4 eyeSample = shadeEyeball(N, viewDir, uLook, uPupilDilation, uAlert, uTime, isPupil);
        metaPupil = isPupil;

        float upperShadow = smoothstep(0.0, 0.13 + uSquint * 0.08, dUpper);
        float lowerShadow = smoothstep(0.0, 0.06, dLower);
        float cornerShadow = smoothstep(0.0, 0.14, cornerLimit);
        float lidAO = mix(0.24, 1.0, upperShadow) * mix(0.58, 1.0, lowerShadow) * mix(0.32, 1.0, cornerShadow);

        float lashNoise = noise2(vec2(pe.x * 42.0, pe.y * 12.0));
        float lashShadow = 1.0 - (1.0 - upperShadow) * 0.40 * lashNoise;

        finalCol = eyeSample.rgb * lidAO * lashShadow * insideEye;
    }

    if (insideEye < 0.999) {
        float distOutside = max(0.0, -apertureSigned);
        vec3 surround = shadeOrbitalSurround(pe, uLook, uBlink, uSquint, uAlert, uTime,
                                             upperY, lowerY, distOutside);

        if (disc > 0.0 && uBlink > 0.03) {
            float tHit = -b - sqrt(disc);
            vec3 hitPos = ro + rd * tHit;
            vec3 N = normalize(hitPos - sphereCenter);

            float openUpper, openLower;
            getEyelidCurves(pe.x, uLook.y, 0.0, uSquint, openUpper, openLower);
            float inOpenSocket = smoothstep(-0.02, 0.03, min(min(openUpper - pe.y, pe.y - openLower), 1.12 - abs(pe.x)));

            if (inOpenSocket > 0.01) {
                vec3 lightDir = normalize(vec3(-0.18, 0.45, 0.88));
                float lidLit = pow(max(dot(N, lightDir), 0.0), 1.45);
                float lidTex = fbm(pe * 6.5 + vec2(0.0, uBlink * 1.1));
                float lashCrease = exp(-pow(distOutside * 26.0, 2.0));
                float lidLum = smoothstep(0.26, 0.86, lidLit * 0.72 + lidTex * 0.28) * (1.0 - lashCrease * 0.65);

                vec3 lidCol = mix(vec3(0.75, 0.14, 0.17), vec3(0.90, 0.89, 0.89), smoothstep(0.30, 0.78, lidLit));
                lidCol = mix(lidCol, vec3(0.84, 0.14, 0.17), lashCrease * 0.80);
                vec3 closedLid = lidCol * (lidLum * 0.76 + lashCrease * 0.36);
                surround = mix(surround, max(surround, closedLid), inOpenSocket * smoothstep(0.03, 0.32, uBlink));
            }
        }

        finalCol = mix(surround, finalCol, insideEye);
    }

    FragColor = vec4(clamp(finalCol, 0.0, 1.0), metaPupil);
}
)GLSL";

static const char* ASCII_FRAG_SHADER = R"GLSL(
#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform sampler2D uGlyphAtlas;
uniform vec2  uResolution;
uniform vec2  uCellSize;
uniform float uTime;
uniform float uAlert;
uniform float uGlitch;

const int RAMP_LEN = 24;
const int RAMP[24] = int[](
    32, 46, 58, 39, 34, 94, 33, 40,
    41, 47, 92, 63, 118, 73, 120, 97,
    89, 119, 100, 107, 90, 109, 36, 36
);

float hash21(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float sampleGlyph(int asciiCode, vec2 localUV) {
    int idx = clamp(asciiCode - 32, 0, 95);
    int col = idx % 16;
    int row = idx / 16;
    vec2 cellUV = vec2(localUV.x, 1.0 - localUV.y);
    cellUV = clamp(cellUV, vec2(0.02), vec2(0.98));
    vec2 atlasUV = (vec2(float(col), float(row)) + cellUV) / vec2(16.0, 6.0);
    return texture(uGlyphAtlas, atlasUV).r;
}

float luma(vec3 c) {
    return dot(c, vec3(0.30, 0.55, 0.15));
}

void main() {
    vec2 fragCoord = vUV * uResolution;

    if (uGlitch > 0.01) {
        float rowId = floor(fragCoord.y / uCellSize.y);
        float glitchRand = hash21(vec2(rowId, floor(uTime * 24.0)));
        if (glitchRand > 0.90) {
            fragCoord.x += (glitchRand - 0.95) * 180.0 * uGlitch;
        }
    }

    vec2 cellIndex = floor(fragCoord / uCellSize);
    vec2 localUV   = fract(fragCoord / uCellSize);
    vec2 gridCount = uResolution / uCellSize;
    vec2 cellCenterUV = (cellIndex + 0.5) / gridCount;
    vec2 stepUV = 1.0 / gridCount;

    vec4 sC = texture(uSceneTex, cellCenterUV);
    vec4 sL = texture(uSceneTex, cellCenterUV - vec2(stepUV.x, 0.0));
    vec4 sR = texture(uSceneTex, cellCenterUV + vec2(stepUV.x, 0.0));
    vec4 sD = texture(uSceneTex, cellCenterUV - vec2(0.0, stepUV.y));
    vec4 sU = texture(uSceneTex, cellCenterUV + vec2(0.0, stepUV.y));

    if (sC.a > 0.48) {
        FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec3 col = sC.rgb * 0.78 + (sL.rgb + sR.rgb + sD.rgb + sU.rgb) * 0.055;

    float maxCh = max(col.r, max(col.g, col.b));
    float lum = mix(luma(col), maxCh, 0.78);

    float cellNoise = hash21(cellIndex + vec2(floor(uTime * 4.5) * 0.07, 0.0));
    if (lum > 0.05 && lum < 0.30) {
        lum += (cellNoise - 0.5) * 0.06;
    }

    if (lum < 0.06) {
        FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    float shaped = pow(clamp(lum * 1.12, 0.0, 1.0), 0.72);
    int rampIdx = int(clamp(floor(shaped * float(RAMP_LEN)), 1.0, float(RAMP_LEN - 1)));
    int asciiCode = RAMP[rampIdx];

    float gx = max(sR.r, sR.g) - max(sL.r, sL.g);
    float gy = max(sU.r, sU.g) - max(sD.r, sD.g);
    float gradMag = length(vec2(gx, gy));

    if (gradMag > 0.28 && lum < 0.48) {
        float ang = atan(gy, gx);
        float absAng = abs(ang);
        if (absAng < 0.38) asciiCode = 40;
        else if (absAng > 2.76) asciiCode = 41;
        else if (ang > 0.38 && ang < 1.18) asciiCode = 92;
        else if (ang < -0.38 && ang > -1.18) asciiCode = 47;
        else if (ang > 1.96 && ang < 2.76) asciiCode = 47;
        else if (ang < -1.96 && ang > -2.76) asciiCode = 92;
        else if (gy > 0.0) asciiCode = 94;
        else asciiCode = 118;
    }

    if (rampIdx == 21 && cellNoise > 0.74) asciiCode = 90;
    if (rampIdx == 20 && cellNoise > 0.78) asciiCode = 107;

    float glyphMask = sampleGlyph(asciiCode, localUV);

    float normScale = 1.0 / max(maxCh, 0.001);
    vec3 pureHue = col * normScale;
    float redness = clamp(pureHue.r - pureHue.g, 0.0, 1.0);
    pureHue = mix(pureHue, vec3(0.92, 0.17, 0.21), redness * (0.35 + 0.25 * uAlert));

    float glyphGain = mix(0.60, 1.06, smoothstep(0.06, 0.55, lum));
    vec3 outCol = pureHue * glyphGain * glyphMask;
    FragColor = vec4(outCol, 1.0);
}
)GLSL";

static const char* POST_FRAG_SHADER = R"GLSL(
#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uAsciiTex;
uniform sampler2D uGlyphAtlas;
uniform vec2  uResolution;
uniform float uTime;
uniform float uEnableFX;
uniform float uAlert;
uniform float uPreset;
uniform int   uShowHud;
uniform float uHudAlpha;
uniform int   uHudLen;
uniform int   uHudChars[64];

float sampleGlyphHUD(int asciiCode, vec2 localUV) {
    int idx = clamp(asciiCode - 32, 0, 95);
    int col = idx % 16;
    int row = idx / 16;
    vec2 cellUV = vec2(localUV.x, 1.0 - localUV.y);
    cellUV = clamp(cellUV, vec2(0.02), vec2(0.98));
    vec2 atlasUV = (vec2(float(col), float(row)) + cellUV) / vec2(16.0, 6.0);
    return texture(uGlyphAtlas, atlasUV).r;
}

void main() {
    vec2 uv = vUV;
    vec2 texel = 1.0 / uResolution;

    vec3 base = texture(uAsciiTex, uv).rgb;
    vec3 col = base;

    if (uEnableFX > 0.5 && uPreset < 2.5) {
        vec3 bloom = vec3(0.0);
        float r1 = 2.0;
        float r2 = 4.8;

        bloom += texture(uAsciiTex, uv + texel * vec2( r1,  0.0)).rgb * 0.14;
        bloom += texture(uAsciiTex, uv + texel * vec2(-r1,  0.0)).rgb * 0.14;
        bloom += texture(uAsciiTex, uv + texel * vec2( 0.0,  r1)).rgb * 0.14;
        bloom += texture(uAsciiTex, uv + texel * vec2( 0.0, -r1)).rgb * 0.14;

        bloom += texture(uAsciiTex, uv + texel * vec2( r2,  r2)).rgb * 0.08;
        bloom += texture(uAsciiTex, uv + texel * vec2(-r2,  r2)).rgb * 0.08;
        bloom += texture(uAsciiTex, uv + texel * vec2( r2, -r2)).rgb * 0.08;
        bloom += texture(uAsciiTex, uv + texel * vec2(-r2, -r2)).rgb * 0.08;

        float redR = texture(uAsciiTex, uv + texel * vec2(1.4, 0.0)).r;
        float redL = texture(uAsciiTex, uv - texel * vec2(1.4, 0.0)).r;
        vec3 redHalo = vec3((redR + redL) * 0.5, 0.0, 0.0) * (0.07 + 0.10 * uAlert);

        float bloomStrength = (uPreset > 0.5 && uPreset < 1.5) ? 0.52 : 0.30;
        col += bloom * bloomStrength + redHalo;

        float scan = 0.95 + 0.05 * sin(gl_FragCoord.y * 1.55);
        col *= scan;

        vec2 vp = uv - 0.5;
        float vig = 1.0 - dot(vp, vp) * 0.38;
        col *= clamp(vig, 0.65, 1.0);
    }

    if (uShowHud != 0 && uHudLen > 0) {
        float charW = clamp(uResolution.y * 0.0125, 7.5, 12.5);
        float charH = charW * 1.75;
        float totalW = float(uHudLen) * charW;
        float startX = (uResolution.x - totalW) * 0.5;
        float startY = clamp(uResolution.y * 0.028, 16.0, 32.0);

        vec2 p = gl_FragCoord.xy;
        if (p.x >= startX && p.x < startX + totalW && p.y >= startY && p.y < startY + charH) {
            int ci = int(floor((p.x - startX) / charW));
            if (ci >= 0 && ci < uHudLen && ci < 64) {
                vec2 luv = vec2(fract((p.x - startX) / charW), (p.y - startY) / charH);
                float g = sampleGlyphHUD(uHudChars[ci], luv);
                vec3 hudCol = mix(vec3(0.88, 0.88, 0.88), vec3(0.95, 0.22, 0.24), uAlert * 0.65);
                col = mix(col, hudCol, g * uHudAlpha);
            }
        }
    }

    col = max(col, vec3(0.010, 0.010, 0.012));
    FragColor = vec4(col, 1.0);
}
)GLSL";

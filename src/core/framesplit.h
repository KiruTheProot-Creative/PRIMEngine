// framesplit.h : how the frame's numbers for the shaders (FrameCB, app.h) are sorted: by how often they change. They used to be one block of
// constants; a graphics driver watches constants and builds a faster version of a shader for values that seem to stay - with the sun moving,
// its colours stay ALMOST the same, and the driver built and threw away versions without end (five cores busy, NVIDIA).
//   VIEW  (t121): the camera, the drawing pass
//   RARE  (t122): settings and the look of a place
//   WORLD (t120): sun, sky, weather, clocks
// All of them plain buffers now (a tbuffer in the shader: read the same way), never taken for fixed: with only WORLD so, the driver was calm
// while the camera stood and built versions again as soon as he walked (4 cores, stops of 60 to 200 ms, 17 GB of saved shaders). The same for
// the numbers of a chunk or model (t123), the lamps' clusters (t124) and a model's material (t125)
// X(member of FrameCB, name in block.hlsl, how many float4). The same order as in the shader (a test compares them).
#pragma once
#define FRAME_VIEW(X) \
    X(viewProj, gViewProj, 4) X(shadowVP, gShadowVP, 4) X(camF, gCamF, 1) X(camR, gCamR, 1) X(camU, gCamU, 1) X(camPos, gCamPos, 1) X(clipPlane, gClipPlane, 1) X(mirror, gMirror, 1) \
    X(skyVP, gSkyVP, 4) X(occVP, gOccVP, 4) X(waterVP, gWaterVP, 4) X(histVP, gHistVP, 4) X(histCam, gHistCam, 1) X(skyVol, gSkyVolO, 1) X(voxO, gVoxO, 1) X(voxM, gVoxM, 1) \
    X(planar, gPlanar, 1) X(probeO, gProbeO, 1) X(probeB, gProbeB, 1) X(probeM, gProbeM, 1) X(aa, gAA, 1) X(lookFog, gLookFog, 1)
#define FRAME_RARE(X) \
    X(proj, gProj, 1) X(depth, gDepth, 1) X(refl, gRefl, 1) X(ao, gAOSet, 1) X(shadow2, gShadow2, 1) X(surf, gSurf, 1) X(gi, gGI, 1) X(probeP, gProbeP, 1) X(water, gWater, 1) \
    X(env, gEnv, 1) X(envPart, gEnvPart, 1) X(envPartColor, gEnvPartColor, 1) X(lookFogCol, gLookFogCol, 1)
#define FRAME_WORLD(X) \
    X(sunDir, gSunDir, 1) X(sunColor, gSunColor, 1) X(ambient, gAmbient, 1) X(fogRange, gFogRange, 1) X(skyTop, gSkyTop, 1) X(skyHorizon, gSkyHorizon, 1) X(sunGlow, gSunGlow, 1) \
    X(shadowInfo, gShadowInfo, 1) X(volume, gVolume, 1) X(extra, gExtra, 1) X(weather, gWeather, 1) X(weather2, gWeather2, 1) X(cascVP, gCascVP, 16) X(cascR, gCascR, 1) X(cascTexel, gCascTexel, 1) \
    X(precip, gPrecip, 1) X(occ, gOcc, 1) X(splash, gSplash, 8) X(minLight, gMinLight, 1) X(water2, gWater2, 1) X(rainX, gRainX, 1) X(wet2, gWet2, 1) X(visFx, gVisFx, 1) X(visFx2, gVisFx2, 1) \
    X(visSplat, gVisSplat, 1) X(hill, gHill, 1) X(hill2, gHill2, 1) X(blocks, gBlocks, 1)

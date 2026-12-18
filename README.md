# ReShade shaders
 
**AMD FidelityFX Contrast Adaptive Sharpening**  
An accurate port of AMD FFX CAS.  
Ported from: https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/54fbaafdc34716811751bea5032700e78f5a0f33/sdk/include/FidelityFX/gpu/cas/ffx_cas.h

**Modified AMD FidelityFX Contrast Adaptive Sharpening**  
Modified AMD FFX CAS.  
Rescaled the effect of sharpening, now sharpness = 0 means no sharpening and sharpness = 1 is same as before.  
Instead of using only green channel it uses luma.  
Ported from: https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/54fbaafdc34716811751bea5032700e78f5a0f33/sdk/include/FidelityFX/gpu/cas/ffx_cas.h

**AMD FidelityFX Robust Contrast Adaptive Sharpening**  
An accurate port of AMD FFX RCAS.  
Ported from: https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/54fbaafdc34716811751bea5032700e78f5a0f33/sdk/include/FidelityFX/gpu/fsr1/ffx_fsr1.h

**AMD FidelityFX Linear Film Grain Aplicator**  
An acucurate port of AMD FFX LFGA using blue noise as the grain source.  
Note: The required blue noise texture (LFGANoise.png) is in the Texures folder.  
Ported from: https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/54fbaafdc34716811751bea5032700e78f5a0f33/sdk/include/FidelityFX/gpu/fsr1/ffx_fsr1.h

**Color Management System (CMS)**  
Color management system provided trough generated 3D LUT using a fast trilinear interpolation or a high quality tetrahidral interpolation.  
Note: To generate required 3D LUT for your game and display use provided CMSLUTGenerator.

**Draw Overlay**  
Draw an image overlay. Most usefull for crosshairs.  
Note: Required overlay.png texture should be of the same size as a game resolution (back buffer size). The texture background should be transparent.

**Gamma**  
Apply gamma Tone Response Curve (TRC). Assumes sRGB (TRC) input.

**XeGTAO**  
Ground truth-based ambient occlusion (GTAO).  
Not compatible with DirectX 9, you can use DXVK as a workaround.  
Ported from: https://github.com/GameTechDev/XeGTAO

## Addons

**AnyUpscale**  
A spatial upscaler.

**AccurateFPSLimiter**  
An accurate FPS limiter.

**UpgradeSwapEffect**  
Upgrades DXGI swapchain to flip model and enable tearing (modern borderless window).  
Notes: Use only on DX10+ games.

**UpgradeRenderTargets**  
Upgrades render targets to higher precision formats.

**AfterimageGraphicalUpgrade**  
Graphical upgrade for Afterimage. See Addons/AfaterimageGraphicalUpgrade for details.

**BFBC2GraphicalUpgrade**  
Graphical upgrade for Battlefield: Bad Company 2. See Addons/BFBC2GraphicalUpgrade for details.

**BioshockGraphicalUpgrade**  
Graphical upgrade for Bioshock. See Addons/BioshockGraphicalUpgrade for details.

**Bioshock2GraphicalUpgrade**  
Graphical upgrade for Bioshock 2. See Addons/Bioshock2GraphicalUpgrade for details.

**BioShockInfiniteGraphicalUpgrade**  
Graphical upgrade for BioShock Infinite. See Addons/BioShockInfiniteGraphicalUpgrade for details.

**CrysisGraphicalUpgrade**  
Graphical upgrade for Crysis. See Addons/CrysisGraphicalUpgrade for details.

**DeusExHRGraphicalUpgrade**  
Graphical upgrade for Deus Ex: Human Revolution. See Addons/DeusExHRGraphicalUpgrade for details.

**DeusExMDGraphicalUpgrade**  
Graphical upgrade for Deus Ex: Mankind Divided. See Addons/DeusExMDGraphicalUpgrade for details.

**DiscoElysiumGraphicalUpgrade**  
Graphical upgrade for Disco Elysium. See Addons/DiscoElysiumGraphicalUpgrade for details.

**Dishonored2GraphicalUpgrade**  
Graphical upgrade for Dishonored 2. See Addons/Dishonored2GraphicalUpgrade for details.

**DishonoredDOTOGraphicalUpgrade**  
Graphical upgrade for Dishonored: Death of the Outsider. See Addons/DishonoredDOTOGraphicalUpgrade for details.

**Fallout4GraphicalUpgrade**  
Graphical upgrade for Fallout 4. See Addons/Fallout4GraphicalUpgrade for details.

**FarCry2GraphicalUpgrade**  
Graphical upgrade for Far Cry 2. See Addons/FarCry2GraphicalUpgrade for details.

**FrostpunkGraphicalUpgrade**  
Graphical upgrade for Frostpunk. See Addons/FrostpunkGraphicalUpgrade for details.

**GrisGraphicalUpgrade**  
Graphical upgrade for Gris. See Addons/GrisGraphicalUpgrade for details.

**HadesGraphicalUpgrade**  
Graphical upgrade for Hades. See Addons/HadesGraphicalUpgrade for details.

**HollowKnightGraphicalUpgrade**  
Graphical upgrade for Hollow Knight. See Addons/HollowKnightGraphicalUpgrade for details.

**INSIDEGraphicalUpgrade**  
Graphical upgrade for INSIDE. See Addons/INSIDEGraphicalUpgrade for details.

**KingdomComeDeliveranceGraphicalUpgrade**  
Graphical upgrade for Kingdom Come: Deliverance. See Addons/KingdomComeDeliveranceGraphicalUpgrade for details.

**MiddleEarthShadowOfWarGraphicalUpgrade**  
Graphical upgrade for Middle-earth: Shadow of War. See Addons/MiddleEarthShadowOfWarGraphicalUpgrade for details.

**MonsterHunterWorldGraphicalUpgrade**  
Graphical upgrade for Monster Hunter: World. See Addons/MonsterHunterWorldGraphicalUpgrade for details.

**MortalKombat11GraphicalUpgrade**  
Graphical upgrade for Mortal Kombat 11. See Addons/MortalKombat11GraphicalUpgrade for details.

**PreyGraphicalUpgrade**  
Graphical upgrade for Prey (2017). See Addons/PreyGraphicalUpgrade for details.

**SlayTheSpireGraphicalUpgrade**  
Graphical upgrade for Slay the Spire. See Addons/SlayTheSpireGraphicalUpgrade for details.

**TheElderScrollsVSkyrimGraphicalUpgrade**  
Graphical upgrade for The Elder Scrolls V: Skyrim Special Edition. See Addons/TheElderScrollsVSkyrimGraphicalUpgrade for details.

**TheEvilWithin2GraphicalUpgrade**  
Graphical upgrade for The Evil Within 2. See Addons/TheEvilWithin2GraphicalUpgrade for details.

**TheWitcher3GraphicalUpgrade**  
Graphical upgrade for The Witcher 3: Wild Hunt (classic). See Addons/TheWitcher3GraphicalUpgrade for details.
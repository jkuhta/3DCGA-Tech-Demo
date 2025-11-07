# 3DCGA - Tech Demo (Group 17)

**Authors:** Darian Samsoedien, Jan Kuhta  
**Course:** CS4515 - 3D Computer Graphics and Animation  
**Title:** 3D Tech Demo  
**Date:** 05.11.2025

---

(for the percents I just did an estimate for now idk tbh)

## Group Members and Work Division

| Student Name      | Implemented Features                            | Percentage Indication per Feature |
| ----------------- | ----------------------------------------------- | --------------------------------- |
| Darian Samsoedien | - Advanced shading & PBR pipeline               | 10%                               |
|                   | - Normal mapping                                | 10%                               |
|                   | - Smooth Bezier path                            | 10%                               |
|                   | - Hierarchical rover animation & wheel movement | 10%                               |
|                   | - Constant speed Bezier traversal               | 10%                               |
| Jan Kuhta         | - Multiple viewpoints                           | 5%                                |
|                   | - TODO: document remaining feature              | 5%                                |

---

## Project Overview

This tech demo showcases multiple real-time rendering techniques implemented in C++ and OpenGL.  
All features are toggleable from the in-app UI, and the scene demonstrates the integration of advanced shading,
animation, and procedural effects.

## Implemented Features

Below is an overview of all implemented features and where they can be toggled in the UI.
( ** I Think this table is redundant ** )

| ID  | Feature             | Description                                   | ImgUi                | Hotkey  | Time spent |
| --- | ------------------- | --------------------------------------------- | -------------------- | ------- | ---------- |
| F1  | Multiple viewpoints | Switching between world view and object view. | Dropdown: Viewpoint  | 1/2     | 3h         |
| F2  | Basic shading:      | Diffuse-only per-fragment shading (uses Kd).  | Dropdown: Shading    | 3/4/5/6 | 2h         |
| F3  | Material controls   | Kd,Ks,Shininess,Roughness                     | Colorpickers,sliders | —       | 0.5h       |
| F4  | One point light     | Editable position and color                   | Sliders              | —       | 0.5h       |

### F1. Multiple viewpoints

This feature allows the user to switch between the world view and the object view. World view is where the user can
move the camera freely around the scene (W, S, A, D, R, F and rotate with the mouse). Object view is where the
camera is fixed behind the object, and the user can move the object around (W, S, A, D) while the camera follows.

Dropdown: Viewpoint + select viewpoint option
Hotkey: 1 (World view) / 2 (Object view)

This feature was implemented similarly to exercise 4.1, using the Camera class from camera.cpp. The World View
camera behaves similarly to exercise 4.1. On the other hand, the Object View camera gets information about object
position and rotation via setFollowTarget(). Then in Camera::updateInput() the camera position and orientation is
recalculated with object data to always maintain the fixed position behind and above the object.
Switching between cameras works via the UI dropdown, and the setUserInteraction() is called accordingly to choose the
active camera. Active camera is then used to calculate the view matrix which is passed to the shaders.

### F2. Advanced Shading

I extended `shaders/shader_lit_frag.glsl` to switch between Lambert, Phong, Blinn-Phong, Albedo,
and a more advanced GGX based PBR model. The shading modes can be switched using the GUI or the hotkeys 4-7.

For the PBR functionality I took inspiration from LearnOpenGL: using `D_GGX` to get the normal distributed term,
`G_Smith` applies the masking factor, and `F_Schlick` approximates Fresnel [2]. I used the kd/ks values to approximate metallic, which is sent through the shared material uniforms to be used in the shader.

TODO: Screenshot 1 - Side-by-side comparison of Blinn-Phong vs PBR on the rover hull.
TODO: Screenshot 2 - Shading UI showing the mode combo and toggles.

# F3. Material controls

Editable **Kd**, **Ks**, **Shininess**, **Roughness**.
The shadingModes struct was reused from excerice 3, and the values are editable by the gui.

**UI:** Color pickers **Kd**, **Ks**; sliders **Shininess**, **Roughness**  
**Hotkeys:** —

### F4. Normal Mapping

Normal mapping is used on the terrain meshes to make the dunes. On the CPU `Terrain::accumulateTangents()` calculates, for every vertex, a coordinate frame that is made up of three vectors: the surface normal and two perpendicular directions along the surface. The vertex shader keeps
ensure orthogonality. This is to ensure the fragment shader knows how to rotate the normal map data into world space. In `mapNormal()` we sample two normal textures, blend them based using vertex height, and scale the effect with the **Normal Strength**. The **Normal Strength** can be adjusted using the slider under \*\*Window -> Normal Mapping.
This approach takes inspiration from the method described in LearnOpenGL's normal mapping chapter [3].

The **Use Normal Map** can be used to switch between normal map modes.

TODO: Screenshot 1 - Terrain close-up with normal mapping on vs off.
TODO: Screenshot 2 - UI showing the Normal Strength slider and Flip Normal Y checkbox.

### F5. Environmental mapping

https://tools.wwwtyro.net/space-3d/index.html#animationSpeed=1&fov=80&nebulae=true&pointStars=true&resolution=1024&seed=1ku1w9tim0u8&stars=true&sun=false
https://sketchfab.com/3d-models/mars-base-2bc6660c63b24158bdded20ff5d2235e
TODO

### F6. Smooth Paths

The UFO autopilot function is made possible through the `SmoothPath` class.
There are a number of bezier segment samples placed in a circle like area
(center, radius, and height are all editable in the UI). Catmull-Rom splines make it easy to pass through every waypoint
with nice curvature, so `catmullRomClosedToBeziers()` converts that spline into a chain of cubic Bezier segments that the
rest of the path code can evaluate efficiently. The `m_segmentCount` slider simply controls how many samples we take
around the circle, which changes how wavy the final loop becomes.

Toggling **Draw path** renders the polyline with `m_unlitShader`, which both proves the "renderable curve" requirement
and doubles as a debugging overlay. When **UFO follows path** is enabled, ImGui exposes live controls for **Path speed**,
**Bezier segments**, and the orbit transform, so you can sculpt the path in real time while the UFO keeps flying.

TODO: Screenshot 1 - Path visualization enabled while the UFO follows it.
TODO: Screenshot 2 - Smooth Path UI with path speed, segment count, and draw toggle visible.

### F7. Hierarchical transformations

The rover is loaded as a collection of sub-meshes, so `RoverController::initialize()` inspects mesh names and bounds to
auto-detect the body, wheel hubs, tires, and antenna. Each part gets its own model matrix inside `m_partMatrices`, and
`updateMatrices()` applies the parent transform first (`Mrover`), then spins wheels around their local pivot with
`aboutPivot()`. This gives us true hierarchical animation entirely in code without relying on imported armatures.

`updateControls()` listens to the arrow keys: Left/Right yaw the chassis, Up accelerates forward, Down brakes/reverses.
I grab the terrain height a bit ahead of the rover so the chassis smoothly follows the dunes, and ImGui exposes a **Wheel
speed** slider for quick tuning. All of those matrices feed directly into `Application::drawPartLit`, so every wheel and
tire animates independently while staying parented to the body.

TODO: Screenshot 1 - Rover mid-turn showing independent wheel rotations.
TODO: Screenshot 2 - Diagram of the part hierarchy or the rover UI block.

### FX. Procedural generated terrain

valueNoise vs Perlin noise
FBM
different textures for different heights: https://www.lotpixel.com/texture-library/ground-textures?credit=free&page=4
flat terrain near the base
gentle assymetry (one side mountains one side sea)
https://adrianb.io/2014/08/09/perlinnoise.html
https://iquilezles.org/articles/fbm/

### FE. Move at constant speed along a Bezier curve

Uniform motion along a curved path looked wrong when some segments were denser than others, so I reparameterized the
path by arc length. `SmoothPath::rebuildLUT()` now stores `(t, s)` samples per segment using five-point Gaussian
quadrature for accurate cumulative lengths, and `SmoothPath::sample()` inverts that table with a few Newton iterations
to recover the Bezier parameter for a requested distance [9]. The controller keeps both representations in sync: when
**Constant speed** is checked, `m_ufoS` advances in meters per second; otherwise we simply step along the Bezier parameter.

The UI shows **Arc length s**, **Bezier param**, and **Instant speed** readouts, making it easy to verify that the
constant-speed mode removes the oscillations. Use **Path speed** to slow the UFO down and observe how even sharp turns
feel consistent, then toggle constant speed off to see the original acceleration spikes.

TODO: Screenshot 1 - Graph overlay showing constant vs non-constant speed along the path.
TODO: Screenshot 2 - Smooth Path UI with the Constant speed checkbox highlighted.

### F. Day Night cycle

sun movement - trigonometry
skybox blending

###

---

## Demo Video

**Video link:** [Add Google Drive link]

> The demo video provides an overview of all implemented techniques and UI toggles.  
> Duration: ≤ 5 minutes.  
> Commentary explains each feature as it is shown.

---

## References

Include citations or URLs for:

- Any external tutorials, documentation, or books used [1]
- Third-party models, textures, or assets (with licenses)
- Any code snippets or ideas adapted (clearly referenced)

[1] **UFO 3D Model**  
Nieves, H. (2013). UFO 3D model. Available at: https://free3d.com/3d-model/ufo-21509.html  
License: Free for personal and commercial use

[2] **LearnOpenGL - PBR Lighting**  
de Vries, J. (n.d.). Physically Based Rendering. Available at: https://learnopengl.com/PBR/Lighting

[3] **LearnOpenGL - Normal Mapping**  
de Vries, J. (n.d.). Normal Mapping. Available at: https://learnopengl.com/Advanced-Lighting/Normal-Mapping

[4] **LotPixel Ground Texture Library**  
LotPixel. (n.d.). Free ground textures. Available at: https://www.lotpixel.com/texture-library/ground-textures?credit=free&page=4

[5] **Space 3D Skybox Generator**  
wwwtyro. (2014). Procedural nebula skybox tool. Available at: https://tools.wwwtyro.net/space-3d/index.html

[6] **Mars Base Environment**  
Sketchfab creator Astex (2019). Mars Base. Available at: https://sketchfab.com/3d-models/mars-base-2bc6660c63b24158bdded20ff5d2235e

[7] **Perlin Noise Notes**  
Biagioli, A. (2014). Perlin Noise explained. Available at: https://adrianb.io/2014/08/09/perlinnoise.html

[8] **Fractal Brownian Motion**  
Quilez, I. (2012). fbm. Available at: https://iquilezles.org/articles/fbm/

[9] **A Primer on Bezier Curves - Arc Length**  
Pomax (2023). Arc length parameterization. Available at: https://pomax.github.io/bezierinfo/#arclength

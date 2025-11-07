# 3DCGA - Tech Demo (Group 17)

**Authors:** Darian Samsoedien, Jan Kuhta  
**Course:** CS4515 - 3D Computer Graphics and Animation  
**Title:** 3D Tech Demo  
**Date:** 05.11.2025

---

(for the percents we just did an estimate for now idk tbh)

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

We extended `shaders/shader_lit_frag.glsl` to switch between Lambert, Phong, Blinn-Phong, Albedo,
and a more advanced GGX based PBR model. The shading modes can be switched using the GUI or the hotkeys 4-7.

For the PBR functionality we took inspiration from LearnOpenGL: using `D_GGX` to get the normal distributed term,
`G_Smith` applies the masking factor, and `F_Schlick` approximates Fresnel [2]. We used the kd/ks values to approximate metallic, which is sent through the shared material uniforms to be used in the shader.

![Lambert shading focus](images/lamber-shading.png)  
**Lambert shading**

![PBR shading with reflections](images/pbr-shading.png)  
**GGX/PBR shading**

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
We tried a single normal texture first, but layering two maps by height gave the dunes more contrast, so that is used in the final approach.

![Normal mapping disabled](images/normal-mapping-off.png)  
**Terrain without Normal Map**

![Normal mapping enabled](images/normal-mapping-on.png)  
**Terrain with Normal Map**

### F5. Environmental mapping

https://tools.wwwtyro.net/space-3d/index.html#animationSpeed=1&fov=80&nebulae=true&pointStars=true&resolution=1024&seed=1ku1w9tim0u8&stars=true&sun=false
https://sketchfab.com/3d-models/mars-base-2bc6660c63b24158bdded20ff5d2235e
TODO

### F6. Smooth Paths

`SmoothPath` is used to make a path for the UFO to follow. For this funcition evenly spaced waypoints on a circle are dropped (center, radius, and
height all have ImGui sliders). Those points within the circle use a Catmull-Rom spline because that curve automatically passes
through every point and gives smooth tangents. The helper then calls
`catmullRomClosedToBeziers()` to convert the spline into cubic Bezier segments, which the rest of the system (rendering,
arc-length sampling, constant-speed motion) can work with [4][5]. The `m_segmentCount` slider controls the amount of
waypoints we place, higher values produce a rounder loop, lower values make the circle more edgy.

Toggle the **Draw path** box to render the path via `m_unlitShader`, to have a nice visual for the curve.
When enabling **UFO follows path**, live controls for **Path speed**, **Bezier
segments**, are accessable so the loop can be reshaped while the UFO keeps flying. We used Catmull-Rom points and converted them to beziers because it made it easier to see the rounded curves during debugging

![Smooth path with 3 segments](images/bezier-curve-3-segments.png)  
**Bezier curve with 3 segments**

![Smooth path with 8 segments](images/bezier-curve-8-segments.png)  
**Bezier curve with 8 segments**

### F7. Hierarchical transformations

The rover model from Free3D [6] is split into many sub meshes, so `RoverController::initialize()` scans their names and
boxes to figure out which part belongs to what like the main body, wheels, tires, and the antenna. Every sub mesh first gets its own
transform inside `m_partMatrices`, and `updateMatrices()` first applies the full rover transform (`Mrover`). Then
`aboutPivot()` gets used to rotate each wheel around its own center. For this feature, we took inspiration from the transformation and model tutorials from OpenGL [7][8], and implemented it in our code.

`updateControls()` uses the arrow keys (Left/Right turn the rover, Up drives forward, Down reverses). The rover can be accessed by using the `rover view` in the `viewpoint` dropdown. Then the rover can be used to move it with the arrow keys. The per part matrices are passed
straight into `Application::drawPartLit`, to make every wheel spins, while remaining attached to the main body.

![Rover before steering input](images/rover-before-turning.png)  
**Rover before moving**

![Rover after steering input](images/rover-after-turning.png)  
**Rover after moving**
Note: This feature can be best seen in the video.

### FX. Procedural generated terrain

valueNoise vs Perlin noise
FBM
different textures for different heights: https://www.lotpixel.com/texture-library/ground-textures?credit=free&page=4
flat terrain near the base
gentle assymetry (one side mountains one side sea)
https://adrianb.io/2014/08/09/perlinnoise.html
https://iquilezles.org/articles/fbm/

### FE. Move at constant speed along a Bezier curve

Added a toggle for the UFO to move at constant speed along the bezier curve, without this feature the speed fluctuates along the curve.
Before uniform motion along a curved path looked wrong when some segments were denser than others, so we reparameterized the
path by arc length. `SmoothPath::rebuildLUT()` now stores `(t, s)` samples for each segment so we know the distance that
is travelled on a segment, and `SmoothPath::sample()` follows that to find the matching Bezier parameter for a specific
distance[4]. The controller ensures that both representations match: when **Constant speed** is checked,
`m_ufoS` advances in meters per second, otherwise we simply step along the Bezier parameter.

The UI exposed the user to **Arc length s**, **Bezier param**, and **Instant speed** readouts, which lets us see the difference between the constant speed mode turned on and off. **Path speed** can be used to slow the UFO down and observe on the different segments, you can toggle constant speed off to see the difference. The difference is very apparant when adjusting the bezier curve segments amont to 3 segments. We also considered easing the acceleration spikes, but arc-length reparameterization ensures uniform travel even if the path control points change, so this solution is used.

![Before constant speed toggle](images/bezier-curve-constans-speed-before.png)  
**UFO following the path without constant speed, you can see the speed fluctuating**

![After constant speed toggle](images/bezier-curve-constant-speed-after.png)  
**UFO following the path with constant speed, the speed is not fluctuating**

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

[4] **A Primer on Bezier Curves - Arc Length**  
Pomax (2023). Arc length parameterization. Available at: https://pomax.github.io/bezierinfo/#arclength

[5] **Catmull-Rom to Bezier Conversion**  
Pomax (2023). Catmull-Rom splines. Available at: https://pomax.github.io/bezierinfo/#catmullconv

[6] **Moon Rover V1 Model**  
Free3D. (n.d.). Moon Rover V1. Available at: https://free3d.com/3d-model/moon-rover-v1--833874.html

[7] **LearnOpenGL - Transformations**  
de Vries, J. (n.d.). Transformations. Available at: https://learnopengl.com/Getting-started/Transformations

[8] **LearnOpenGL - Model Loading**  
de Vries, J. (n.d.). Model Loading. Available at: https://learnopengl.com/Model-Loading/Model

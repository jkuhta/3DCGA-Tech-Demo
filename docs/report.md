---
geometry: "top=2cm, bottom=2cm, left=1.5cm, right=1.5cm"
pdf-engine: xelatex
---

# 3DCGA - Tech Demo (Group 17)

**Authors:** Darian Samsoedien (5571685), Jan Kuhta (6539653)  
**Course:** CS4515 - 3D Computer Graphics and Animation  
**Title:** 3D Tech Demo  
**Date:** 05.11.2025

---

## Group Members and Work Division

| Student Name          | Feature ID | Implemented Features                          | Percentage of work per Feature per author |
| --------------------- | ---------- | --------------------------------------------- | ----------------------------------------- |
| **Darian Samsoedien** | F2         | Advanced shading & PBR pipeline               | 100%                                      |
|                       | F4         | Normal mapping                                | 100%                                      |
|                       | F6         | Smooth Bezier path                            | 100%                                      |
|                       | F7         | Hierarchical rover animation & wheel movement | 100%                                      |
|                       | FE1        | Constant speed Bezier traversal               | 100%                                      |
| **Jan Kuhta**         | F1         | Multiple viewpoints                           | 100%                                      |
|                       | F3         | Material textures and properties              | 100%                                      |
|                       | F5         | Skybox and environmental mapping              | 100%                                      |
|                       | FE2        | Shadows for multiple light sources            | 100%                                      |
|                       | FE3        | Procedurally generated infinite terrain       | 100%                                      |
|                       | FE4        | Changing lighting conditions                  | 100%                                      |

---

## Project Overview

This tech demo showcases multiple real-time rendering techniques implemented in C++ and OpenGL.  
All features are toggleable from the in-app UI, and the scene demonstrates the integration of advanced shading,
animation, and procedural effects. Below we describe the implementation of each feature, including the UI controls and
screenshots.

### F1. Multiple viewpoints

This feature allows the user to switch between the world view and the object views. World view is where the user can
move the camera freely around the scene (W, S, A, D, R, F and rotate with the mouse). Object view is where the
camera is fixed behind the object, and the user can move the object around while the camera follows. There are two main
objects, UFO (W, S, A, D, Space) [1] and rover (Left, Right, Up, Down) [6].

Dropdown: Viewpoint + select viewpoint option  
Hotkeys:

- 1 (World view)
- 2 (Object view - UFO) Movement: W, S, A, D, R, F, Space
- 3 (Object view - Rover) Movement: Left, Right, Up, Down

This feature was implemented similarly to exercise 4.1, using the Camera class from camera.cpp. The World View
camera behaves similarly to exercise 4.1. On the other hand, the Object View camera gets information about the object’s
position and rotation via setFollowTarget(). Then in Camera::updateInput(), the camera position and orientation are
recalculated with object data to always maintain the fixed position behind and above the object.
Switching between cameras works via the UI dropdown, and setUserInteraction() is called accordingly to choose the
active camera. The active camera is then used to calculate the view matrix, which is passed to the shaders.

![Object view](images/world-view.png){ width=60% .center }  
**World view**

![Object view](images/ufo-view.png){ width=60% .center }  
**Object view - UFO**

![World view](images/rover-view.png){ width=60% .center }  
**Object view - Rover**

### F2. Advanced Shading

We extended `shaders/shader_lit_frag.glsl` to switch between Lambert, Phong, Blinn-Phong, Albedo,
and a more advanced GGX-based PBR model. The shading modes can be switched using the GUI in the **shading** section or
the hotkeys 4-7.

For the PBR functionality, we took inspiration from LearnOpenGL: using `D_GGX` to get the normal distribution term,
`G_Smith` applies the masking factor, and `F_Schlick` approximates Fresnel [2]. We used the kd/ks values to approximate metallic, which is sent through the shared material uniforms to be used in the shader.

![Lambert shading focus](images/lambert-shading.png){ width=60% .center }  
**Lambert shading**

![PBR shading with reflections](images/pbr-shading.png){ width=60% .center }  
**GGX/PBR shading**

### F3. Material controls

We used several different material properties to control the appearance of the terrain and the main objects. For the
main objects, the material properties were read from the .mtl files and passed directly to the shader in the
`GPUMesh()`. Each object consists of several meshes, and each mesh has its own material properties in the .mtl file
constructor. For the main meshes, the material properties we used were **Kd**, **Ks**, **Shininess**, and
**Transparency**. **Metallic** and **Roughness** were calculated from **Kd** and **Ks**.

For the terrain, we used material textures. There are two different terrain materials: Sandstone [9] and Stone [10].
For each material, we used the following texture maps: **Albedo**, **Normal**, **Roughness**, **Specular**, and \*
\*Ambient
Occlusion\*\*. The maps are parsed as Texture objects, and we bind them to the shader in the `Terrain::bindMaterial()`
function as struct TerrainMaterial. In the shader, we use `fragTexCoord` to sample the texture maps. We sample both
materials
and linearly interpolate between them based on the height of the terrain (between heights 1.0 and 5.0 for Sandstone and
Stone, respectively).

**UI:** With the checkbox `Use Material Texture`, you can turn the usage of textures on and off. (Note: Usage of the
Normal Map is
controlled in the Normal Mapping section.) The checkbox `Use material if no textures` controls if basic material
properties are
used if no textures are available. If unchecked, there will be a debug view showing surface normals.

![Material textures](images/mat-textures.png){ width=60% .center }  
**Material textures**

![Without material textures](images/not-mat-textures.png){ width=60% .center }  
**Without material textures (Also Normal Mapping disabled)**

![Debug view](images/debug.png){ width=60% .center }  
**Debug view - normals**

### F4. Normal Mapping

Normal mapping is used on the terrain meshes to make the dunes. On the CPU, `Terrain::accumulateTangents()` calculates,
for every vertex, a coordinate frame that is made up of three vectors: the surface normal and two perpendicular
directions along the surface. The vertex shader keeps
orthogonality. This is to ensure the fragment shader knows how to rotate the normal map data into world space. In
`mapNormal()` we sample two normal textures, blend them based on vertex height, and scale the effect with the **Normal
Strength**. The **Normal Strength** and normal mapping options are in the GUI under the **Normal Mapping Terrain** part.
This approach takes inspiration from the method described in LearnOpenGL’s normal mapping chapter [3].

The **Use Normal Map** checkbox can be used to switch between normal map modes.
We tried a single normal texture first, but layering two maps by height gave the dunes more contrast, so that is used in the final approach.

![Normal mapping disabled](images/normal-mapping-off.png){ width=60% .center }  
**Terrain without Normal Map**

![Normal mapping enabled](images/normal-mapping-on.png){ width=60% .center }  
**Terrain with Normal Map**

### F5. Skybox and environmental mapping

To implement environmental mapping, we first needed to implement a skybox using the cubemap technique [15]. We created a
class `Skybox` with the function `loadCubemap()` that loads a cubemap from a list of 6 images and
`setCubemapParameters()` that
sets cubemap parameters. Once we had a cubemap, we rendered the skybox using a separate shader `skybox.glsl` and
sampled the uniform samplerCube. We optimized the performance so that we rendered the skybox after all other
renders. This way, many pixels were discarded during the depth test. To make this work, we adjusted the vertex shader to
output a depth value of 1.0 by setting `gl_Position = pos.xyww`, ensuring the skybox always appears behind all other
objects.

Having the cubemap, it was now possible to implement environmental mapping. For that, we used reflection, which is a
property where the object reflects the color of the environment. We passed the uniform samplerCube to the main shader.
We calculated the reflection vector using the normal and the view vector and used it to sample the cubemap. To apply the
reflection, we added the reflection color to the final color, multiplying it by the metallic coefficient and strength
coefficient set in the UI.

Another technique for environmental mapping is refraction, which is the change in the direction of light due to the
change in the material the light passes through. Refraction is usually used for water-like surfaces in combination with
reflection. Due to time limitations, we could not implement a water-like surface; therefore, only reflection was used
for
environmental mapping.

Used textures for the skybox are explained in section FE4. Day Night cycle.

**UI:**

- Checkbox `Use Skybox` toggles rendering the skybox on and off.
- Checkbox `Use Environmental Map` toggles environmental mapping on and off.
- Slider `Environmental Map Strength` controls the strength of the reflection.

![Skybox](images/skybox.png){ width=60% .center }  
**Skybox**

![Environmental mapping](images/environmental-mapping.png){ width=60% .center }  
**Environmental mapping**

### F6. Smooth Paths

`SmoothPath` is used to make a path for the UFO to follow. For this function, evenly spaced waypoints on a circle are
dropped (center, radius, and
height all have ImGui sliders). Those points within the circle use a Catmull-Rom spline because that curve automatically passes
through every point and gives smooth tangents. The helper then calls
`catmullRomClosedToBeziers()` to convert the spline into cubic Bezier segments, which the rest of the system (rendering,
arc-length sampling, constant-speed motion) can work with [4][5]. The `m_segmentCount` slider controls the number of
waypoints we place — higher values produce a rounder loop, lower values make the circle more edgy.

Toggle the **Draw path** box to render the path via `m_unlitShader`, to have a nice visual for the curve.
When enabling **UFO follows path**, live controls for **Path speed** and **Bezier
segments** are accessible, so the loop can be reshaped while the UFO keeps flying. The controls for the smooth paths can
all be found under **Smooth Path (Ufo)** in the GUI. We used Catmull-Rom points and converted them to Beziers because it
made it easier to see the rounded curves during debugging.

![Smooth path with 3 segments](images/bezier-curve-3-segments.png){ width=60% .center }  
**Bezier curve with 3 segments**

![Smooth path with 8 segments](images/bezier-curve-8-segments.png){ width=60% .center }  
**Bezier curve with 8 segments**

### F7. Hierarchical transformations

The rover model from Free3D [6] is split into many sub-meshes, so `RoverController::initialize()` scans their names and
boxes to figure out which part belongs to what, like the main body, wheels, tires, and the antenna. Every sub-mesh first
gets its own
transform inside `m_partMatrices`, and `updateMatrices()` first applies the full rover transform (`Mrover`). Then
`aboutPivot()` gets used to rotate each wheel around its own center. For this feature, we took inspiration from the
transformation and model tutorials from OpenGL [7][8] and implemented it in our code.

`updateControls()` uses the arrow keys (Left/Right turn the rover, Up drives forward, Down reverses). The rover can be
accessed by using the `rover view` in the `viewpoint` dropdown. The rover can be moved around with the arrow keys. There
is a toggle for the hierarchical transformations to see the difference in moving the rover when turned off vs. turned
on. This toggle can be found in the **Hierarchical Transformation** section. The per-part matrices are passed into
`Application::drawPartLit` to make every wheel spin while remaining attached to the main body.

![Rover hierarchy disabled](images/rover-hierarchical-off.png){ width=60% .center }  
**Hierarchical transforms toggled off, the wheels no longer move.**

![Rover hierarchy enabled](images/rover-hierarchical-on.png){ width=60% .center }  
**Hierarchical transforms toggled on, the wheels move when the rover is moving.**

Note: This feature can be best seen in the video. After turning on the hierarchical transformations feature, you can see
the wheels moving whenever the rover moves.

### FE1. Move at constant speed along a Bezier curve

A toggle was added for the UFO to move at constant speed along the Bezier curve; without this feature, the speed
fluctuates along the curve.
Before, uniform motion along a curved path looked wrong when some segments were denser than others, so we
reparameterized the
path by arc length. `SmoothPath::rebuildLUT()` now stores `(t, s)` samples for each segment so we know the distance that
is traveled on a segment, and `SmoothPath::sample()` follows that to find the matching Bezier parameter for a specific
distance [4]. The controller ensures that both representations match: when **Constant speed** is checked,
`m_ufoS` advances in meters per second; otherwise, we simply step along the Bezier parameter.

The UI exposes the user to **Arc length s**, **Bezier param**, and **Instant speed** readouts, which let us see the
difference between the constant speed mode turned on and off. **Path speed** can be used to slow the UFO down and
observe the different segments. You can toggle constant speed off to see the difference. The difference is very apparent
when adjusting the Bezier curve segment amount to 3 segments. These toggles can all be found in the GUI under the \*
\*Smooth Path (Ufo)\*\* part. We also considered easing the acceleration spikes, but arc-length reparameterization ensures
uniform travel even if the path control points change, so this solution is used.

![Before constant speed toggle](images/bezier-curve-constans-speed-before.png){ width=60% .center }  
**UFO following the path without constant speed — you can see the speed fluctuating**

![After constant speed toggle](images/bezier-curve-constant-speed-after.png){ width=60% .center }  
**UFO following the path with constant speed — the speed is not fluctuating**

### FE2. Shadows for multiple light sources

Our demo features two point light sources. Therefore, we implemented shadows for those two light sources. Even though
our implementation includes only two light sources, our code is structured in a for loop; therefore, we could easily add
more lights to the scene to render even more shadows. For demo purposes, we decided to use only two.

Shadows are implemented by extending the code from exercise 4. First, we generate framebuffers for each light source.
In `Application::update()` we first perform a shadow pass for each light source. We want to
capture shadows from all our objects (Base, UFO, and Rover), as well as the terrain, so we render all meshes to a depth
texture for each light source. We use simple shaders (shadow.vert and shadow.frag) to render the depth texture to the
depth buffer, similar to exercise 4. We pass all the depth textures to the main shader, where we sample them to
determine if the fragment is in shadow or not. We also perform PCF to reduce shadow acne. We multiply the
calculated shadow coefficient with the final color.

**UI:**

- Checkbox `Use Shadows` toggles rendering shadows on and off.

![Shadows](images/shadows.png){ width=60% .center }  
**Shadows**

![Shadows disabled](images/shadows-disabled.png){ width=60% .center }  
**Shadows disabled**

### FE3. Procedural generated terrain

We implemented terrain using procedural terrain generation. Additionally, we implemented infinite terrain generation by
loading/unloading tiles on the fly.
For terrain, we are using a separate class `Terrain`. We call `Terrain::update()` in each loop to update the terrain
based on the camera position. To implement infinite terrain, we use a tiling technique. Each tile has its own x and z
coordinates, based on tileSize. So in every update, we find the tile under the camera. At each point in time, we render
`renderDistance` tiles in each direction, forming a grid. Every time the camera moves, we check if new tiles need to be
loaded or unloaded. To load tiles, we call `Terrain::loadTile()`, and to unload tiles, we call `Terrain::unloadTile()`.
If
a new tile has to be drawn, we call `Terrain::createTileMesh()`, which creates vertices and triangles based on the
parameter
`subdivisions` and calculates triangle normals.

Each vertex in the created tile gets its position in the world. If the checkbox `Use Procedural generated terrain` is
not
checked, the terrain is flat (y coordinate is 0).
Otherwise, we set the height of each vertex with the `Terrain::getTerrainHeight()` function. To generate varied terrain
heights procedurally, we use Perlin noise [13] combined with fractal Brownian motion (FBM) [14]. Perlin noise provides
smooth, continuous pseudo-random values over 2D space, which avoids the blocky artifacts of simpler techniques like
value noise.
FBM enhances Perlin noise by summing multiple layers (octaves) of noise at increasing frequencies and decreasing
amplitudes, producing natural-looking detail across scales. Compared to value noise, which interpolates random values at
grid points, Perlin noise produces smoother gradients and fewer sharp transitions, making it more suitable for realistic
terrain. Because of that, we decided to use Perlin noise. Only Perlin noise, however, did not yet produce
natural-looking terrain. To improve it, we used several loops of FBM and adjusted the parameters `amplitude`,
`frequency`, and
`persistence`. We tweaked the algorithm in a way to produce a flat surface near (0,0,0) to place our main objects.
Also, we added a slight asymmetry along the x-axis to produce hills on one side and lower areas on the other side.

By adding several layers of terrain textures, material textures, and normal mapping, we achieved a natural-looking
terrain.

When moving the object (UFO) around, there can be collisions with the terrain. To prevent this, we call
`Terrain::getTerrainHeight()` also in the `updateObjectMovement()` function and update the UFO position to always float
above
the surface.

**UI:**

- Checkbox `Use Procedural generated terrain` toggles rendering procedural terrain on and off (off -> flat terrain)
- Checkbox `Use Infinite terrain` toggles rendering infinite terrain on and off
- Button `Regenerate terrain` - when changing the above values, you should regenerate the terrain by clicking this
  button to see
  the changes.

![Flat terrain](images/flat-terrain.png){ width=60% .center }  
**Flat terrain**

![Procedural terrain](images/procedural-terrain.png){ width=60% .center }  
**Procedural terrain**

### FE4. Day-Night Cycle

To simulate a day-night cycle, we apply motion to our light sources. We use sinusoidal motion to simulate the
movement of the two light sources, which is relative to the daytime coefficient [0.0, 1.0], incremented in each
update. The second light source has a slight offset from the other. We update positions for each light source in
`Application::updateLights()` and calculate new light space matrices, which are passed to the shaders. Since shadows are
also updated in each frame, we can see that the shadows move according to the light source movement.

As described in
section F5, we use a skybox. We use two different sets of six images for the skybox — one for the day and one for the
night.
We pass both samplerCubes to the main shader, and blend them using interpolation to simulate the transition
between day and night. All skybox images were generated using Space 3D Skybox Generator [11].

**UI:**

- Checkbox `Use Skybox` toggles rendering the skybox on and off.
- Checkbox `Use Environmental Map` toggles environmental mapping on and off.
- Slider `Environmental Map Strength` controls the strength of the reflection.

![Day](images/day.png){ width=60% .center }  
**Day**

![Night](images/night.png){ width=60% .center }  
**Night**

![Light sources](images/light-sources.png){ width=60% .center }  
**Light sources**

---

## Demo Video

**Video link:** https://drive.google.com/drive/folders/1Vc-kiUfS1WAmjUVcxdv4JAH1VXCmNfbM?usp=sharing

---

## References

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

[9] **LotPixel Material texture - Sandstone**
Free Natural Coarse Sandstone Texture (409). Available
at: https://www.lotpixel.com/texture/free-natural-coarse-sandstone-texture-409
License: Free for personal and commercial use

[10] **LotPixel Material texture - Stone**
Free Rugged Natural Stone Texture (420). Available
at: https://www.lotpixel.com/texture/free-rugged-natural-stone-texture-420
License: Free for personal and commercial use

[11] **Space 3D Skybox Generator**  
wwwtyro. (2014). Procedural nebula skybox tool. Available at: https://tools.wwwtyro.net/space-3d/index.html
License: Free for personal and commercial use

[12] **Mars Base Environment**  
Sketchfab creator Astex (2019). Mars Base. Available at: https://sketchfab.com/3d-models/mars-base-2bc6660c63b24158bdded20ff5d2235e

[13] **Perlin Noise Notes**  
Biagioli, A. (2014). Perlin Noise explained. Available at: https://adrianb.io/2014/08/09/perlinnoise.html

[14] **Fractal Brownian Motion**  
Quilez, I. (2012). fbm. Available at: https://iquilezles.org/articles/fbm/

[15] **LearnOpenGL - Cubemaps**  
de Vries, J. (n.d.). Normal Mapping. Available at: https://learnopengl.com/Advanced-OpenGL/Cubemaps

// #include "Image.h"
#include "mesh.h"
#include "texture.h"
// Always include window first (because it includes glfw, which includes GL which needs to be included AFTER glew).
// Can't wait for modules to fix this stuff...
#include <framework/disable_all_warnings.h>

#include <ranges>

#include "camera.h"
#include "rover_controller.h"
#include "skybox.h"
#include "stb/stb_image.h"
#include "terrain.h"
#include "ufo_controller.h"
DISABLE_WARNINGS_PUSH()
#include <glad/glad.h>
// Include glad before glfw3
#include <GLFW/glfw3.h>
#include <imgui/imgui.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
DISABLE_WARNINGS_POP()
#include <framework/shader.h>
#include <framework/window.h>
#include <functional>
#include <iostream>
#include <vector>

class Application
{
   public:
    Application()
        : m_window("Final Project", glm::ivec2(1024, 1024), OpenGLVersion::GL41),
          m_terrainTexture(RESOURCE_ROOT
                           "resources/terrain/Natural_Coarse_Sandstone_jyglhodhp_2k/"
                           "Natural_Coarse_Sandstone_jyglhodhp_2k_Albedo.jpg"),
          m_terrainTexture2(
              RESOURCE_ROOT
              "resources/terrain/Rugged_Natural_Stone_ljkfbjoqu_2k/Rugged_Natural_Stone_ljkfbjoqu_2k_Albedo.jpg"),
          m_worldCamera(&m_window, glm::vec3(-6.0f, 2.5f, 2.5f), -glm::vec3(-3.5f, 0.5f, 2.0f)),
          m_objectCamera(&m_window, glm::vec3(0.0f, 1.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f)),
          m_carCamera(&m_window, glm::vec3(0.0f, 1.2f, 4.0f), glm::vec3(0.0f, 0.0f, 0.0f)),
          m_activeCamera(&m_worldCamera),
          m_terrain(m_terrainParameters)

    {
        m_window.registerKeyCallback(
            [this](int key, int scancode, int action, int mods)
            {
                if (action == GLFW_PRESS)
                    onKeyPressed(key, mods);
                else if (action == GLFW_RELEASE)
                    onKeyReleased(key, mods);
            });

        m_window.registerMouseMoveCallback(std::bind(&Application::onMouseMove, this, std::placeholders::_1));
        m_window.registerMouseButtonCallback(
            [this](int button, int action, int mods)
            {
                if (action == GLFW_PRESS)
                    onMouseClicked(button, mods);
                else if (action == GLFW_RELEASE)
                    onMouseReleased(button, mods);
            });

        m_ufoMeshes   = GPUMesh::loadMeshGPU(RESOURCE_ROOT "resources/ufo/flying_Disk_flying.obj", true);
        m_baseMeshes  = GPUMesh::loadMeshGPU(RESOURCE_ROOT "resources/environment/MarsBase.obj");
        m_roverMeshes = GPUMesh::loadMeshGPU(RESOURCE_ROOT "resources/rover/14014_Moon_Rover_V1_l1.obj", true);

        m_roverController.initialize(m_roverMeshes);

        std::vector<std::string> cubemapFacesDay   = {"resources/skybox/day/right.png", "resources/skybox/day/left.png",
                                                      "resources/skybox/day/top.png",   "resources/skybox/day/bottom.png",
                                                      "resources/skybox/day/front.png", "resources/skybox/day/back.png"};
        std::vector<std::string> cubemapFacesNight = {
            "resources/skybox/night/right.png",  "resources/skybox/night/left.png",  "resources/skybox/night/top.png",
            "resources/skybox/night/bottom.png", "resources/skybox/night/front.png", "resources/skybox/night/back.png"};
        m_cubemapTexDay   = Skybox::loadCubemap(cubemapFacesDay);
        m_cubemapTexNight = Skybox::loadCubemap(cubemapFacesNight);
        m_skyboxVAO       = Skybox::createSkyboxVAO();

        m_objectCamera.setFollowTarget(&m_meshPosition, &m_meshRotation);
        m_carCamera.setFollowTarget(&m_roverController.position(), &m_roverController.euler());

        m_ufoController.initialize();

        try
        {
            ShaderBuilder defaultBuilder;
            defaultBuilder.addStage(GL_VERTEX_SHADER, RESOURCE_ROOT "shaders/shader_vert.glsl");
            defaultBuilder.addStage(GL_FRAGMENT_SHADER, RESOURCE_ROOT "shaders/shader_frag.glsl");
            m_defaultShader = defaultBuilder.build();

            ShaderBuilder shadowBuilder;
            shadowBuilder.addStage(GL_VERTEX_SHADER, RESOURCE_ROOT "shaders/shadow_vert.glsl");
            shadowBuilder.addStage(GL_FRAGMENT_SHADER, RESOURCE_ROOT "Shaders/shadow_frag.glsl");
            m_shadowShader = shadowBuilder.build();

            ShaderBuilder litBuilder;
            litBuilder.addStage(GL_VERTEX_SHADER, RESOURCE_ROOT "shaders/shader_vert.glsl");
            litBuilder.addStage(GL_FRAGMENT_SHADER, RESOURCE_ROOT "shaders/shader_lit_frag.glsl");
            m_litShader = litBuilder.build();

            ShaderBuilder skyboxBuilder;
            skyboxBuilder.addStage(GL_VERTEX_SHADER, RESOURCE_ROOT "shaders/skybox_vert.glsl");
            skyboxBuilder.addStage(GL_FRAGMENT_SHADER, RESOURCE_ROOT "shaders/skybox_frag.glsl");
            m_skyboxShader = skyboxBuilder.build();

            ShaderBuilder lightBuilder;
            lightBuilder.addStage(GL_VERTEX_SHADER, RESOURCE_ROOT "shaders/light_vert.glsl");
            lightBuilder.addStage(GL_FRAGMENT_SHADER, RESOURCE_ROOT "shaders/light_frag.glsl");
            m_lightShader = lightBuilder.build();

            ShaderBuilder unlitBuilder;
            unlitBuilder.addStage(GL_VERTEX_SHADER, RESOURCE_ROOT "shaders/unlit_color_vert.glsl");
            unlitBuilder.addStage(GL_FRAGMENT_SHADER, RESOURCE_ROOT "shaders/unlit_color_frag.glsl");
            m_unlitShader = unlitBuilder.build();

            // Any new shaders can be added below in similar fashion.
            // ==> Don't forget to reconfigure CMake when you do!
            //     Visual Studio: PROJECT => Generate Cache for ComputerGraphics
            //     VS Code: ctrl + shift + p => CMake: Configure => enter
            // ....
        }
        catch (ShaderLoadingException e)
        {
            std::cerr << e.what() << std::endl;
        }

        for (int i = 0; i < 2; ++i)
        {
            glGenFramebuffers(1, &m_framebuffers[i]);
            glGenTextures(1, &m_shadowTextures[i]);

            glBindTexture(GL_TEXTURE_2D, m_shadowTextures[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, m_shadowWidth, m_shadowWidth, 0, GL_DEPTH_COMPONENT,
                         GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
            float borderColor[] = {1.0, 1.0, 1.0, 1.0};
            glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

            glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffers[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_shadowTextures[i], 0);
            glDrawBuffer(GL_NONE);
            glReadBuffer(GL_NONE);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                std::cerr << "ERROR: Shadow framebuffer " << i << " is not complete!" << std::endl;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }
    }

    void update()
    {
        int dummyInteger = 0;  // Initialized to 0
        while (!m_window.shouldClose())
        {
            // This is your game loop

            m_window.updateInput();

            if (m_selectedViewpoint == 1)
                updateObjectMovement();

            m_activeCamera->updateInput();

            m_terrain.update(m_activeCamera->cameraPos());

            // Increment skybox rotation and update skybox rotation matrix
            m_skyboxRotation += 0.005f;
            glm::mat4 skyboxRotation =
                glm::rotate(glm::mat4(1.0f), glm::radians(m_skyboxRotation), glm::vec3(0.0f, 1.0f, 0.0f));

            // Use ImGui for easy input/output of ints, floats, strings, etc...
            imgui();

            float dt = 1.0f / 60.0f;  // or compute real delta
            m_roverController.update(dt, m_window, m_terrainParameters.useProceduralTerrain);
            m_ufoController.update(dt);

            // Clear the screen
            glClearColor(0.2f, 0.2f, 0.2f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glBlendFunc(GL_ONE, GL_ONE);

            if (m_wire_frame_enabled)
            {
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);  // * this renders the triangles as wireframe
            }

            // --- Day / Night Cycle (change lights positions) ---
            {
                if (m_animateDayCycle)
                    m_daytime += m_daytimeSpeed;
                if (m_daytime > 1.0f)
                    m_daytime -= 1.0f;

                // Sun 1
                float phi0 = m_daytime * 2.0f * glm::pi<float>();
                float x0   = m_lights[0].distanceFromOrigin * std::cos(phi0);
                float z0   = m_lights[0].distanceFromOrigin * std::sin(phi0);
                float y0   = m_lights[0].distanceFromOrigin * std::sin(phi0 * 0.5f);
                m_lights[0].position =
                    glm::vec3(x0 + m_activeCamera->cameraPos().x, y0, z0 + m_activeCamera->cameraPos().z);

                // Sun 2 (slight offset)
                float phi1 = m_daytime * 2.0f * glm::pi<float>() + glm::radians(30.0f);
                float x1   = m_lights[1].distanceFromOrigin * std::cos(phi1);
                float z1   = m_lights[1].distanceFromOrigin * std::sin(phi1);
                float y1   = m_lights[1].distanceFromOrigin * std::sin(phi1 * 0.5f);
                m_lights[1].position =
                    glm::vec3(x1 + m_activeCamera->cameraPos().x, y1, z1 + m_activeCamera->cameraPos().z);
            }

            // --- Calculate lightSpace matrices
            for (int lightIndex = 0; lightIndex < 2; ++lightIndex)
            {
                glm::mat4 lightProjection = glm::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f);
                glm::mat4 lightView =
                    glm::lookAt(m_lights[lightIndex].position, m_activeCamera->cameraPos(), glm::vec3(0, 1, 0));
                m_lightSpaceMatrices[lightIndex] = lightProjection * lightView;
            }

            // --- Perform shadow passes for each light ---
            glCullFace(GL_FRONT);
            glEnable(GL_DEPTH_TEST);

            for (int lightIndex = 0; lightIndex < 2; lightIndex++)
            {
                glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffers[lightIndex]);
                glViewport(0, 0, m_shadowWidth, m_shadowWidth);
                glClearDepth(1.0);
                glClear(GL_DEPTH_BUFFER_BIT);

                m_shadowShader.bind();

                // Render shadow map for static environment meshes
                for (auto& mesh : m_baseMeshes)
                {
                    glm::mat4 model    = m_modelMatrix;  // or however you compute it
                    glm::mat4 lightMVP = m_lightSpaceMatrices[lightIndex] * model;
                    glUniformMatrix4fv(m_shadowShader.getUniformLocation("mvpMatrix"), 1, GL_FALSE,
                                       glm::value_ptr(lightMVP));
                    glBindVertexArray(mesh.getVAO());
                    mesh.draw(m_shadowShader, false);
                }

                // Render shadow map for moving UFO meshes
                for (auto& mesh : m_ufoMeshes)
                {
                    glm::mat4 model = m_ufoController.isFollowing()
                                          ? m_ufoController.modelMatrix()
                                          : glm::rotate(glm::translate(m_modelMatrix, m_meshPosition), m_meshRotation.y,
                                                        glm::vec3(0, 1, 0));

                    glm::mat4 lightMVP = m_lightSpaceMatrices[lightIndex] * model;
                    glUniformMatrix4fv(m_shadowShader.getUniformLocation("mvpMatrix"), 1, GL_FALSE,
                                       glm::value_ptr(lightMVP));
                    glBindVertexArray(mesh.getVAO());
                    mesh.draw(m_shadowShader, false);
                }

                for (int i = 0; i < (int)m_roverMeshes.size(); ++i)
                    drawPartShadow(lightIndex, m_roverController.partMatrix(i), i);

                for (const auto& meshPtr : m_terrain.getTiles() | std::views::values)
                {
                    GPUMesh* mesh = meshPtr.get();

                    glm::mat4 model    = m_modelMatrix;
                    glm::mat4 lightMVP = m_lightSpaceMatrices[lightIndex] * model;
                    glUniformMatrix4fv(m_shadowShader.getUniformLocation("mvpMatrix"), 1, GL_FALSE,
                                       glm::value_ptr(lightMVP));
                    glBindVertexArray(mesh->getVAO());
                    mesh->draw(m_shadowShader, false);
                }

                glBindVertexArray(0);
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
            }
            glCullFace(GL_BACK);
            glViewport(0, 0, m_window.getWindowSize().x, m_window.getWindowSize().y);
            glClearColor(0.4f, 0.4f, 0.5f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            // Render all UFO meshes
            for (GPUMesh& mesh : m_ufoMeshes)
            {
                glm::mat4 model             = m_ufoController.isFollowing()
                                                  ? m_ufoController.modelMatrix()
                                                  : glm::rotate(glm::translate(m_modelMatrix, m_meshPosition), m_meshRotation.y,
                                                                glm::vec3(0, 1, 0));
                glm::mat4 mvpMatrix         = m_projectionMatrix * m_activeCamera->viewMatrix() * model;
                glm::mat3 normalModelMatrix = glm::inverseTranspose(glm::mat3(model));
                bindAndSetup(m_litShader, mvpMatrix, model, normalModelMatrix);

                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

                if (mesh.hasTextureCoords())
                {
                    // m_terrainTexture.bind(
                    //     GL_TEXTURE0);  // TODO this has to be fixed -> meshes can get textures from .mtl
                    glUniform1i(m_litShader.getUniformLocation("colorMap"), 0);
                    glUniform1i(m_litShader.getUniformLocation("hasTexCoords"), GL_TRUE);
                    glUniform1i(m_litShader.getUniformLocation("useMaterial"), GL_FALSE);
                }
                else
                {
                    glUniform1i(m_litShader.getUniformLocation("hasTexCoords"), GL_FALSE);
                    glUniform1i(m_litShader.getUniformLocation("useMaterial"), m_useMaterial);
                }
                glUniform1i(m_litShader.getUniformLocation("useEnvironmentalMapping"), m_useEnvironmentalMapping);
                glUniform1i(m_litShader.getUniformLocation("useNormalMap"), GL_FALSE);
                glUniform1i(m_litShader.getUniformLocation("hasTangents"), GL_FALSE);

                mesh.draw(m_litShader);

                glDisable(GL_BLEND);
            }

            for (int i = 0; i < (int)m_roverMeshes.size(); ++i)
                drawPartLit(m_roverController.partMatrix(i), i);

            // Render base meshes
            for (GPUMesh& mesh : m_baseMeshes)
            {
                glm::mat4 mvpMatrix         = m_projectionMatrix * m_activeCamera->viewMatrix() * m_modelMatrix;
                glm::mat3 normalModelMatrix = glm::inverseTranspose(glm::mat3(m_modelMatrix));

                bindAndSetup(m_litShader, mvpMatrix, m_modelMatrix, normalModelMatrix);
                if (mesh.hasTextureCoords())
                {
                    // m_terrainTexture.bind(
                    //     GL_TEXTURE0);  // TODO this has to be fixed -> meshes can get textures from .mtl
                    glUniform1i(m_litShader.getUniformLocation("colorMap"), 0);
                    glUniform1i(m_litShader.getUniformLocation("hasTexCoords"), GL_TRUE);
                    glUniform1i(m_litShader.getUniformLocation("useMaterial"), GL_FALSE);
                }
                else
                {
                    glUniform1i(m_litShader.getUniformLocation("hasTexCoords"), GL_FALSE);
                    glUniform1i(m_litShader.getUniformLocation("useMaterial"), m_useMaterial);
                }
                glUniform1i(m_litShader.getUniformLocation("useEnvironmentalMapping"), m_useEnvironmentalMapping);
                glUniform1i(m_litShader.getUniformLocation("useNormalMap"), GL_FALSE);
                glUniform1i(m_litShader.getUniformLocation("hasTangents"), GL_FALSE);

                mesh.draw(m_litShader);

                glDisable(GL_BLEND);
            }

            // Render terrain
            {
                glm::mat4 modelMatrix       = m_modelMatrix;
                glm::mat4 mvpMatrix         = m_projectionMatrix * m_activeCamera->viewMatrix() * modelMatrix;
                glm::mat3 normalModelMatrix = glm::inverseTranspose(glm::mat3(modelMatrix));
                bindAndSetup(m_litShader, mvpMatrix, modelMatrix, normalModelMatrix);

                if (m_useTexture)
                {
                    m_terrainTexture.bind(GL_TEXTURE2);
                    glUniform1i(m_litShader.getUniformLocation("colorMap"), 2);
                    m_terrainTexture2.bind(GL_TEXTURE3);
                    glUniform1i(m_litShader.getUniformLocation("colorMap2"), 3);
                    glUniform1i(m_litShader.getUniformLocation("hasTexCoords"), GL_TRUE);
                    glUniform1i(m_litShader.getUniformLocation("useMaterial"), GL_FALSE);
                }
                else
                {
                    glUniform1i(m_litShader.getUniformLocation("hasTexCoords"), GL_FALSE);
                    glUniform1i(m_litShader.getUniformLocation("useMaterial"), m_useMaterial);
                }
                glUniform1i(m_litShader.getUniformLocation("useEnvironmentalMapping"), GL_FALSE);
                glUniform1i(m_litShader.getUniformLocation("useNormalMap"), m_useNormalMap);
                glUniform1i(m_litShader.getUniformLocation("hasTangents"), GL_TRUE);
                if (m_useNormalMap)
                {
                    m_terrainNormal.bind(GL_TEXTURE4);
                    glUniform1i(m_litShader.getUniformLocation("normalMap"), 4);
                    m_terrainNormal2.bind(GL_TEXTURE5);
                    glUniform1i(m_litShader.getUniformLocation("normalMap2"), 5);
                    glUniform1f(m_litShader.getUniformLocation("normalStrength"), m_normalStrength);
                    glUniform1i(m_litShader.getUniformLocation("normalFlipY"), m_normalFlipY);
                }

                m_terrain.render(m_litShader);
            }

            // Render skybox
            if (m_useSkybox)
            {
                glm::mat4 skyboxView = glm::mat4(glm::mat3(m_activeCamera->viewMatrix())) * skyboxRotation;
                float t = glm::clamp(std::sin((m_daytime - 0.25f) * 2.0f * glm::pi<float>()) * 0.5f + 0.5f, 0.0f, 1.0f);

                glDepthMask(GL_FALSE);
                glDepthFunc(GL_LEQUAL);
                m_skyboxShader.bind();
                glUniform1i(m_litShader.getUniformLocation("useNormalMap"), GL_FALSE);
                glUniform1i(m_litShader.getUniformLocation("hasTangents"), GL_FALSE);
                glUniformMatrix4fv(m_skyboxShader.getUniformLocation("view"), 1, GL_FALSE, glm::value_ptr(skyboxView));
                glUniformMatrix4fv(m_skyboxShader.getUniformLocation("projection"), 1, GL_FALSE,
                                   glm::value_ptr(m_projectionMatrix));
                glUniform1f(m_skyboxShader.getUniformLocation("skyboxBlendFactor"), t);

                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_CUBE_MAP, m_cubemapTexDay);
                glUniform1i(m_skyboxShader.getUniformLocation("skyboxDay"), 0);

                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_CUBE_MAP, m_cubemapTexNight);
                glUniform1i(m_skyboxShader.getUniformLocation("skyboxNight"), 1);

                glBindVertexArray(m_skyboxVAO);
                glDrawArrays(GL_TRIANGLES, 0, 36);
                glBindVertexArray(0);

                glDepthMask(GL_TRUE);
                glDepthFunc(GL_LESS);
            }

            m_ufoController.renderPath(m_unlitShader, m_activeCamera->viewMatrix(), m_projectionMatrix);

            if (m_showDebugLights)
            {
                glDepthFunc(GL_LEQUAL);
                glDepthMask(GL_TRUE);
                glDisable(GL_BLEND);
                m_lightShader.bind();
                for (int lightIndex = 0; lightIndex < 2; ++lightIndex)
                {
                    const glm::vec4 clipPos = m_projectionMatrix * m_activeCamera->viewMatrix()
                                              * glm::vec4(m_lights[lightIndex].position, 1.0f);

                    glPointSize(4000.0f);
                    glUniform4fv(m_lightShader.getUniformLocation("pos"), 1, glm::value_ptr(clipPos));
                    glUniform3fv(m_lightShader.getUniformLocation("color"), 1,
                                 glm::value_ptr(m_lights[lightIndex].color));
                    glBindVertexArray(m_skyboxVAO);
                    glDrawArrays(GL_POINTS, 0, 1);
                    glBindVertexArray(0);
                }
            }

            // Disable wireframe rendering after loop
            if (m_wire_frame_enabled)
            {
                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            }
            // Processes input and swaps the window buffer
            m_window.swapBuffers();
        }

        for (int i = 0; i < 2; ++i)
        {
            glDeleteFramebuffers(1, &m_framebuffers[i]);
            glDeleteTextures(1, &m_shadowTextures[i]);
        }
        glDeleteVertexArrays(1, &m_skyboxVAO);
    }

    // In here you can handle key presses
    // key - Integer that corresponds to numbers in https://www.glfw.org/docs/latest/group__keys.html
    // mods - Any modifier keys pressed, like shift or control
    void onKeyPressed(int key, int mods)
    {
        std::cout << "Key pressed: " << key << std::endl;

        // switch viewpoints
        if (key == GLFW_KEY_1)
        {
            m_selectedViewpoint = 0;
            m_worldCamera.setUserInteraction(true);
            m_objectCamera.setUserInteraction(false);
            m_carCamera.setUserInteraction(false);
            m_activeCamera = &m_worldCamera;
        }
        else if (key == GLFW_KEY_2)
        {
            m_selectedViewpoint = 1;
            m_worldCamera.setUserInteraction(false);
            m_objectCamera.setUserInteraction(true);
            m_carCamera.setUserInteraction(false);
            m_activeCamera = &m_objectCamera;
        }
        else if (key == GLFW_KEY_3)
        {
            m_selectedViewpoint = 2;
            m_worldCamera.setUserInteraction(false);
            m_objectCamera.setUserInteraction(false);
            m_carCamera.setUserInteraction(true);
            m_activeCamera = &m_carCamera;
        }
        if (key == GLFW_KEY_UP || key == GLFW_KEY_DOWN)
            m_roverController.onKeyPressed(key);

        if (key == GLFW_KEY_4)
            m_shadingMode = 0;
        else if (key == GLFW_KEY_5)
            m_shadingMode = 1;
        else if (key == GLFW_KEY_6)
            m_shadingMode = 2;
        else if (key == GLFW_KEY_7)
            m_shadingMode = 3;
    }

    // In here you can handle key releases
    // key - Integer that corresponds to numbers in https://www.glfw.org/docs/latest/group__keys.html
    // mods - Any modifier keys pressed, like shift or control
    void onKeyReleased(int key, int mods) { std::cout << "Key released: " << key << std::endl; }

    // If the mouse is moved this function will be called with the x, y screen-coordinates of the mouse
    void onMouseMove(const glm::dvec2& cursorPos)
    {
        std::cout << "Mouse at position: " << cursorPos.x << " " << cursorPos.y << std::endl;
    }

    // If one of the mouse buttons is pressed this function will be called
    // button - Integer that corresponds to numbers in https://www.glfw.org/docs/latest/group__buttons.html
    // mods - Any modifier buttons pressed
    void onMouseClicked(int button, int mods) { std::cout << "Pressed mouse button: " << button << std::endl; }

    // If one of the mouse buttons is released this function will be called
    // button - Integer that corresponds to numbers in https://www.glfw.org/docs/latest/group__buttons.html
    // mods - Any modifier buttons pressed
    void onMouseReleased(int button, int mods) { std::cout << "Released mouse button: " << button << std::endl; }

    // Update object position
    void updateObjectMovement()
    {
        constexpr float objectSpeed      = 0.05f;
        constexpr float rotateSpeed      = 0.01f;
        constexpr float heightSmoothness = 0.1f;

        glm::vec3 forward = glm::vec3(sin(m_meshRotation.y), 0.0f, cos(m_meshRotation.y));

        float targetHeight = Terrain::getTerrainHeight(m_meshPosition.x + forward.x * 0.5f,
                                                       m_meshPosition.z + forward.z * 0.5f, m_useProceduralTerrain)
                             + 1.5f;

        if (m_window.isKeyPressed(GLFW_KEY_W))
            m_meshPosition += forward * objectSpeed;
        if (m_window.isKeyPressed(GLFW_KEY_S))
            m_meshPosition -= forward * objectSpeed;
        if (m_window.isKeyPressed(GLFW_KEY_A))
            m_meshRotation.y += rotateSpeed;
        if (m_window.isKeyPressed(GLFW_KEY_D))
            m_meshRotation.y -= rotateSpeed;
        if (m_window.isKeyPressed(GLFW_KEY_SPACE))
            m_meshPosition.y += objectSpeed;
        else if (m_meshPosition.y > targetHeight + 1.0f)
            m_meshPosition.y -= objectSpeed;
        else
            m_meshPosition.y = glm::mix(m_meshPosition.y, targetHeight, heightSmoothness);
    }

    void imgui()
    {
        ImGui::Begin("Window");

        const char* viewpoints[] = {"World View", "Object View", "Rover View"};
        ImGui::Combo("Viewpoint", &m_selectedViewpoint, viewpoints, 3);
        if (m_selectedViewpoint == 0)
        {
            m_worldCamera.setUserInteraction(true);
            m_objectCamera.setUserInteraction(false);
            m_carCamera.setUserInteraction(false);
            m_activeCamera = &m_worldCamera;
        }
        else if (m_selectedViewpoint == 1)
        {
            m_worldCamera.setUserInteraction(false);
            m_objectCamera.setUserInteraction(true);
            m_carCamera.setUserInteraction(false);
            m_activeCamera = &m_objectCamera;
        }
        else
        {  // 2 = Car View
            m_worldCamera.setUserInteraction(false);
            m_objectCamera.setUserInteraction(false);
            m_carCamera.setUserInteraction(true);
            m_activeCamera = &m_carCamera;
        }
        ImGui::Separator();

        ImGui::Text("Lights");
        ImGui::DragFloat3("Light pos", &m_lights[0].position[0], 0.05f);
        ImGui::ColorEdit3("Light color", &m_lights[0].defaultColor[0]);
        ImGui::DragFloat3("Light 2 pos", &m_lights[1].position[0], 0.05f);
        ImGui::ColorEdit3("Light 2 color", &m_lights[1].defaultColor[0]);
        ImGui::Checkbox("Show Debug Lights", &m_showDebugLights);
        ImGui::Separator();

        ImGui::Text("Shading");
        const char* modes[] = {"Default", "Albedo", "Lambert", "Phong", "Blinn-Phong", "PBR"};
        ImGui::Combo("Mode", &m_shadingMode, modes, 6);
        ImGui::Checkbox("Add Diffuse", &m_useDiffuseInSpecular);
        ImGui::Checkbox("Use Environmental Mapping", &m_useEnvironmentalMapping);
        ImGui::Checkbox("Use material if no texture", &m_useMaterial);
        ImGui::Checkbox("Use Shadows", &m_useShadows);

        ImGui::Separator();
        ImGui::Text("Normal Mapping Terrain");
        ImGui::Checkbox("Use Normal Map", &m_useNormalMap);
        ImGui::SliderFloat("Normal Strength", &m_normalStrength, 0.0f, 2.0f);
        ImGui::Checkbox("Flip Normal Y", reinterpret_cast<bool*>(&m_normalFlipY));

        ImGui::Separator();
        m_ufoController.renderImGui();

        ImGui::Separator();
        ImGui::Text("Terrain");
        ImGui::Checkbox("Wireframe", &m_wire_frame_enabled);
        ImGui::Checkbox("Use Texture", &m_useTexture);

        ImGui::Separator();
        m_roverController.renderImGui();
        ImGui::Checkbox("Use Procedural generated terrain", &m_terrainParameters.useProceduralTerrain);
        ImGui::SliderFloat("Texture Scale", &m_terrainParameters.textureScale, 1.0f, 100.0f);

        if (ImGui::Button("Regenerate Terrain"))
        {
            m_terrain.setParameters(m_terrainParameters);
        }

        ImGui::Separator();
        ImGui::Checkbox("Use Skybox", &m_useSkybox);

        ImGui::Separator();
        ImGui::Checkbox("Animate Day / Night Cycle", &m_animateDayCycle);
        ImGui::SliderFloat("Day Time", &m_daytime, 0.0f, 1.0f);
        ImGui::End();
    }

    void bindAndSetup(Shader& sh, const glm::mat4& mvp, const glm::mat4& model, const glm::mat3& normal)
    {
        sh.bind();
        glUniformMatrix4fv(sh.getUniformLocation("mvpMatrix"), 1, GL_FALSE, glm::value_ptr(mvp));
        glUniformMatrix4fv(sh.getUniformLocation("modelMatrix"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix3fv(sh.getUniformLocation("normalModelMatrix"), 1, GL_FALSE, glm::value_ptr(normal));

        glm::mat4 skyboxRotation =
            glm::rotate(glm::mat4(1.0f), glm::radians(m_skyboxRotation), glm::vec3(0.0f, 1.0f, 0.0f));
        float t = glm::clamp(std::sin((m_daytime - 0.25f) * 2.0f * glm::pi<float>()) * 0.5f + 0.5f, 0.0f, 1.0f);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_cubemapTexDay);
        glUniform1i(m_litShader.getUniformLocation("skyboxDay"), 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_cubemapTexNight);
        glUniform1i(m_litShader.getUniformLocation("skyboxNight"), 1);
        glUniformMatrix4fv(m_litShader.getUniformLocation("skyboxRotation"), 1, GL_FALSE,
                           glm::value_ptr(skyboxRotation));
        glUniform1f(m_litShader.getUniformLocation("skyboxBlendFactor"), t);

        for (int lightIndex = 0; lightIndex < 2; lightIndex++)
        {
            glm::mat4 lightMVP = m_lightSpaceMatrices[lightIndex];

            glUniform3fv(sh.getUniformLocation("lights[" + std::to_string(lightIndex) + "].position"), 1,
                         glm::value_ptr(m_lights[lightIndex].position));
            glUniform3fv(sh.getUniformLocation("lights[" + std::to_string(lightIndex) + "].color"), 1,
                         glm::value_ptr(m_lights[lightIndex].color));
            glUniformMatrix4fv(sh.getUniformLocation("lightMVP[" + std::to_string(lightIndex) + "]"), 1, GL_FALSE,
                               glm::value_ptr(lightMVP));

            glActiveTexture(GL_TEXTURE0 + lightIndex + 6);
            glBindTexture(GL_TEXTURE_2D, m_shadowTextures[lightIndex]);
            glUniform1i(sh.getUniformLocation("texShadow[" + std::to_string(lightIndex) + "]"), lightIndex + 6);
        }
        // Other uniforms
        glUniform1i(sh.getUniformLocation("shadingMode"), m_shadingMode);
        glUniform1i(sh.getUniformLocation("useDiffuse"), m_useDiffuseInSpecular);
        glUniform1i(sh.getUniformLocation("useShadows"), m_useShadows);
        glUniform3fv(sh.getUniformLocation("viewPos"), 1, glm::value_ptr(m_activeCamera->cameraPos()));
    }

    void drawPartLit(const glm::mat4& M, int meshIdx)
    {
        if (meshIdx < 0)
            return;
        glm::mat4 mvp = m_projectionMatrix * m_activeCamera->viewMatrix() * M;
        glm::mat3 nrm = glm::inverseTranspose(glm::mat3(M));
        bindAndSetup(m_litShader, mvp, M, nrm);

        glUniform1i(m_litShader.getUniformLocation("hasTexCoords"), GL_FALSE);
        glUniform1i(m_litShader.getUniformLocation("useMaterial"), GL_TRUE);
        glUniform1i(m_litShader.getUniformLocation("useEnvironmentalMapping"), m_useEnvironmentalMapping);
        glUniform1i(m_litShader.getUniformLocation("useNormalMap"), GL_FALSE);
        glUniform1i(m_litShader.getUniformLocation("hasTangents"), GL_FALSE);

        glBindVertexArray(m_roverMeshes[meshIdx].getVAO());
        m_roverMeshes[meshIdx].draw(m_litShader, true);
    }

    void drawPartShadow(int lightIndex, const glm::mat4& M, int meshIdx)
    {
        if (meshIdx < 0)
            return;
        glm::mat4 lightMVP = m_lightSpaceMatrices[lightIndex] * M;
        glUniformMatrix4fv(m_shadowShader.getUniformLocation("mvpMatrix"), 1, GL_FALSE, glm::value_ptr(lightMVP));
        glBindVertexArray(m_roverMeshes[meshIdx].getVAO());
        m_roverMeshes[meshIdx].draw(m_shadowShader, false);
    }

   private:
    Window m_window;

    bool m_wire_frame_enabled      = false;
    bool m_useTexture              = true;
    bool m_useEnvironmentalMapping = true;
    bool m_useDiffuseInSpecular    = true;

    RoverController m_roverController;
    UfoController   m_ufoController;

    // Shader for default rendering and for depth rendering
    Shader m_defaultShader;
    Shader m_shadowShader;
    Shader m_litShader;
    Shader m_skyboxShader;
    int    m_shadingMode = 0;
    Shader m_lightShader;
    Shader m_unlitShader;

    std::vector<GPUMesh> m_ufoMeshes;
    std::vector<GPUMesh> m_baseMeshes;
    std::vector<GPUMesh> m_roverMeshes;

    Texture   m_terrainTexture;
    Texture   m_terrainTexture2;
    bool      m_useMaterial{true};
    glm::vec3 m_meshPosition{0.0f, 1.5f, 0.0f};
    glm::vec3 m_meshRotation{0.0f, 0.0f, 0.0f};

    unsigned int m_cubemapTexDay;
    unsigned int m_cubemapTexNight;
    unsigned int m_skyboxVAO;
    float        m_skyboxRotation = 0.0f;
    bool         m_useSkybox      = true;

    // Lights
    struct Light
    {
        glm::vec3 position;
        glm::vec3 color;
        glm::vec3 defaultColor;
        bool      is_spotlight;
        float     distanceFromOrigin;
    };
    std::vector<Light> m_lights = {
        {glm::vec3(0.4f, 20.2f, 10.2f), glm::vec3(0.77f, 1.0f, 0.90f), glm::vec3(0.77f, 1.0f, 0.90f), false, 40.0f},
        {glm::vec3(-20.4f, 15.2f, 20.2f), glm::vec3(0.95f, 0.78f, 0.97f), glm::vec3(0.95f, 0.78f, 0.97f), false,
         40.0f}};
    glm::mat4 m_lightSpaceMatrices[2];

    bool m_showDebugLights = false;

    // Viewpoints
    Camera m_worldCamera;
    Camera m_objectCamera;
    Camera m_carCamera;

    Camera* m_activeCamera;
    int     m_selectedViewpoint{0};  // 0 = World, 1 = Object

    TerrainParameters m_terrainParameters{60, 30.0f, 5, 40.0f, true};
    Terrain           m_terrain;
    bool              m_useProceduralTerrain = true;

    Texture m_terrainNormal{RESOURCE_ROOT
                            "resources/terrain/Natural_Coarse_Sandstone_jyglhodhp_2k/"
                            "Natural_Coarse_Sandstone_jyglhodhp_2k_Normal.jpg"};
    Texture m_terrainNormal2{
        RESOURCE_ROOT
        "resources/terrain/Rugged_Natural_Stone_ljkfbjoqu_2k/Rugged_Natural_Stone_ljkfbjoqu_2k_Normal.jpg"};
    bool  m_useNormalMap   = true;
    float m_normalStrength = 1.0f;
    int   m_normalFlipY    = 0;

    // Projection and view matrices for you to fill in and use
    glm::mat4 m_projectionMatrix = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 100.0f);
    glm::mat4 m_viewMatrix       = glm::lookAt(glm::vec3(-1, 1, -1), glm::vec3(0), glm::vec3(0, 1, 0));
    glm::mat4 m_modelMatrix{1.0f};

    // Shadows
    GLuint m_framebuffers[2];
    GLuint m_shadowTextures[2];
    int    m_shadowWidth = 4096 * 2;
    bool   m_useShadows  = true;

    float m_daytime         = 0.5f;     // range 0..1, represents progress of day
    float m_daytimeSpeed    = 0.0001f;  // increment per frame
    bool  m_animateDayCycle = false;    // animate day cycle
};

int main()
{
    Application app;
    app.update();

    return 0;
}

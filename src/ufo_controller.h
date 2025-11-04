#pragma once

#include "SmoothPath.h"

#include <framework/disable_all_warnings.h>
DISABLE_WARNINGS_PUSH()
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
DISABLE_WARNINGS_POP()

#include <glad/glad.h>

#include <framework/shader.h>

class UfoController
{
   public:
    enum class Mode
    {
        Free,
        Follow,
        Autopilot
    };

    UfoController() = default;
    ~UfoController();

    UfoController(const UfoController&)            = delete;
    UfoController& operator=(const UfoController&) = delete;

    void initialize();
    void update(float dt);

    void enableFollow();
    void disableFollow();

    void renderPath(Shader& shader, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix);
    void renderImGui();

    glm::mat4        modelMatrix() const { return m_ufoModel; }
    const glm::vec3& position() const { return m_ufoPos; }

    bool shouldDrawPath() const { return m_drawPath; }
    bool isFollowing() const { return m_mode == Mode::Follow; }

    float&           pathSpeed() { return m_ufoPathSpeed; }
    float            pathSpeed() const { return m_ufoPathSpeed; }
    glm::vec3&       orbitCenter() { return m_orbitCenter; }
    const glm::vec3& orbitCenter() const { return m_orbitCenter; }
    float&           orbitRadius() { return m_orbitRadius; }
    float            orbitRadius() const { return m_orbitRadius; }
    float&           orbitHeight() { return m_orbitHeight; }
    float            orbitHeight() const { return m_orbitHeight; }

    Mode mode() const { return m_mode; }

   private:
    void             rebuildPath();
    static void      catmullRomClosedToBeziers(const std::vector<glm::vec3>& points, std::vector<BezierSeg>& beziers,
                                               float tension = 1.0f);
    static glm::mat4 poseFromTangent(const glm::vec3& position, const glm::vec3& tangent);

    void cleanup();

   private:
    glm::vec3 m_ufoPos{0.0f, 5.0f, 0.0f};
    glm::mat4 m_ufoModel{1.0f};

    SmoothPath m_ufoPath;

    bool  m_drawPath{false};
    float m_ufoPathSpeed{3.0f};
    float m_ufoS{0.0f};
    float m_ufoParam{0.0f};
    bool  m_useConstantSpeed{true};
    float m_lastSpeed{0.0f};
    int   m_segmentCount{8};

    GLuint m_pathVAO{0};
    GLuint m_pathVBO{0};
    int    m_pathVertexCount{0};

    float     m_orbitRadius{6.0f};
    float     m_orbitHeight{5.0f};
    glm::vec3 m_orbitCenter{-8.0f, 0.0f, -3.0f};

    Mode m_mode{Mode::Free};
};

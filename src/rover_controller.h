#pragma once

#include <framework/disable_all_warnings.h>
DISABLE_WARNINGS_PUSH()
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
DISABLE_WARNINGS_POP()

#include <framework/window.h>

#include "mesh.h"

#include <vector>

class RoverController
{
   public:
    RoverController();

    void initialize(const std::vector<GPUMesh>& roverMeshes);

    void onKeyPressed(int key);
    void update(float dt, Window& window, bool useProceduralTerrain);

    const std::vector<glm::mat4>& partMatrices() const { return m_partMatrices; }
    const glm::mat4&              partMatrix(size_t index) const { return m_partMatrices[index]; }

    glm::vec3&       position() { return m_roverPos; }
    const glm::vec3& position() const { return m_roverPos; }

    glm::vec3&       euler() { return m_roverEuler; }
    const glm::vec3& euler() const { return m_roverEuler; }

    float& wheelSpeed() { return m_wheelSpeed; }
    float  wheelSpeed() const { return m_wheelSpeed; }

    void renderImGui();

   private:
    void             updateControls(float dt, Window& window, bool useProceduralTerrain);
    void             updateMatrices(float dt);
    static glm::mat4 aboutPivot(const glm::vec3& pivot, const glm::mat4& rotation);

   private:
    const std::vector<GPUMesh>* m_roverMeshes{nullptr};

    std::vector<glm::mat4> m_partMatrices;
    std::vector<int>       m_wheelIdx;
    std::vector<int>       m_tireIdx;
    std::vector<glm::vec3> m_spinPivot;
    std::vector<glm::vec3> m_spinAxis;

    struct PartInfo
    {
        int       idx{-1};
        glm::vec3 pivot{0};
        glm::vec3 axle{1, 0, 0};
    };

    PartInfo m_bodyPart;
    PartInfo m_antennaPart;

    glm::vec3 m_roverEuler{0.0f};
    glm::vec3 m_roverPos{0.0f, 0.23f, 4.0f};
    glm::mat4 m_roverRot{1.0f};

    float m_roverYaw{0.0f};

    float     m_wheelAngle{0.0f};
    float     m_wheelSpeed{2.5f};
    glm::mat4 m_roverImportFix = glm::rotate(glm::mat4(1.0f), -glm::half_pi<float>(), glm::vec3(1, 0, 0));

    float m_wheelRadius{0.35f};

    float m_tapStep{0.08f};
    float m_spinImpulse{0.0f};

    float m_linearVel{0.0f};
    float m_accel{3.0f};

    float m_wheelAngularVel{0.0f};

    float m_roverRideHeight{0.23f};
    float m_roverHeightSmooth{0.20f};

    bool m_upPrev{false};
    bool m_downPrev{false};

    bool m_useHiearchicalTrans{true};
};

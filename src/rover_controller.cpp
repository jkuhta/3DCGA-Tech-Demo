#include "rover_controller.h"

#include "terrain.h"

#include <framework/disable_all_warnings.h>
DISABLE_WARNINGS_PUSH()
#include <GLFW/glfw3.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
DISABLE_WARNINGS_POP()

#include <imgui/imgui.h>

#include <algorithm>
#include <cctype>
#include <limits>
#include <string>
#include <vector>

namespace
{
constexpr float kTurnRate    = 1.5f;
constexpr float kMaxSpeed    = 1.5f;
constexpr float kTapDistance = 0.12f;
constexpr float kSampleAhead = 0.5f;
constexpr float kMaxYStep    = 0.25f;
}  // namespace

RoverController::RoverController() = default;

void RoverController::initialize(const std::vector<GPUMesh>& roverMeshes)
{
    m_roverMeshes = &roverMeshes;

    m_partMatrices.assign(roverMeshes.size(), glm::mat4(1.0f));
    m_wheelIdx.clear();
    m_tireIdx.clear();
    m_spinPivot.clear();
    m_spinAxis.clear();

    auto toLower = [](const std::string& input)
    {
        std::string result = input;
        std::transform(result.begin(), result.end(), result.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return result;
    };

    struct TmpPart
    {
        int       idx;
        glm::vec3 pivot;
        glm::vec3 extent;
    };

    std::vector<TmpPart> foundWheels;
    std::vector<TmpPart> foundTires;

    auto extentOf = [](const GPUMesh& mesh)
    {
        auto bounds = mesh.bounds();
        return bounds.max - bounds.min;
    };

    auto volume = [](const glm::vec3& extent) { return extent.x * extent.y * extent.z; };

    auto smallestAxis = [](const glm::vec3& extent)
    {
        if (extent.x <= extent.y && extent.x <= extent.z)
            return glm::vec3(1, 0, 0);
        if (extent.y <= extent.x && extent.y <= extent.z)
            return glm::vec3(0, 1, 0);
        return glm::vec3(0, 0, 1);
    };

    int   antennaIdx  = -1;
    float bestBodyVol = -1.0f;
    int   bestBodyIdx = -1;

    for (int i = 0; i < static_cast<int>(roverMeshes.size()); ++i)
    {
        std::string lowerName = toLower(roverMeshes[i].name());
        glm::vec3   extent    = extentOf(roverMeshes[i]);

        const bool isWheelName =
            lowerName.find("wheel") != std::string::npos && lowerName.find("body_wheel") == std::string::npos;
        const bool isTireName = lowerName.find("tire") != std::string::npos;
        const bool isAntenna =
            lowerName.find("antenna") != std::string::npos && lowerName.find("antennae") == std::string::npos;

        if (isWheelName)
        {
            foundWheels.push_back({i, roverMeshes[i].center(), extent});
            continue;
        }
        if (isTireName)
        {
            foundTires.push_back({i, roverMeshes[i].center(), extent});
            continue;
        }
        if (isAntenna && antennaIdx < 0)
        {
            antennaIdx = i;
            continue;
        }

        float partVolume = volume(extent);
        if (partVolume > bestBodyVol)
        {
            bestBodyVol = partVolume;
            bestBodyIdx = i;
        }
    }

    m_bodyPart.idx   = bestBodyIdx;
    m_bodyPart.pivot = (bestBodyIdx >= 0) ? roverMeshes[bestBodyIdx].center() : glm::vec3(0);

    m_antennaPart.idx   = antennaIdx;
    m_antennaPart.pivot = (antennaIdx >= 0) ? roverMeshes[antennaIdx].center() : glm::vec3(0);

    for (const TmpPart& wheel : foundWheels)
    {
        m_wheelIdx.push_back(wheel.idx);
        m_spinPivot.push_back(wheel.pivot);
        m_spinAxis.push_back(smallestAxis(wheel.extent));
    }

    auto pool = foundTires;
    m_tireIdx.reserve(foundWheels.size());

    for (const TmpPart& wheel : foundWheels)
    {
        int   bestIndex = -1;
        float bestDist2 = std::numeric_limits<float>::max();
        for (int j = 0; j < static_cast<int>(pool.size()); ++j)
        {
            glm::vec3 diff = pool[j].pivot - wheel.pivot;
            float     d2   = glm::dot(diff, diff);
            if (d2 < bestDist2)
            {
                bestDist2 = d2;
                bestIndex = j;
            }
        }
        if (bestIndex >= 0)
        {
            m_tireIdx.push_back(pool[bestIndex].idx);
            pool.erase(pool.begin() + bestIndex);
        }
        else
        {
            m_tireIdx.push_back(-1);
        }
    }
}

void RoverController::onKeyPressed(int key)
{
    if (key == GLFW_KEY_UP)
        m_spinImpulse += m_tapStep;
    if (key == GLFW_KEY_DOWN)
        m_spinImpulse -= m_tapStep;
}

void RoverController::update(float dt, Window& window, bool useProceduralTerrain)
{
    updateControls(dt, window, useProceduralTerrain);
    updateMatrices(dt);
}

void RoverController::updateControls(float dt, Window& window, bool useProceduralTerrain)
{
    if (!m_roverMeshes)
        return;

    if (window.isKeyPressed(GLFW_KEY_LEFT))
        m_roverYaw += kTurnRate * dt;
    if (window.isKeyPressed(GLFW_KEY_RIGHT))
        m_roverYaw -= kTurnRate * dt;

    const bool upNow   = window.isKeyPressed(GLFW_KEY_UP);
    const bool downNow = window.isKeyPressed(GLFW_KEY_DOWN);

    const float desiredSpeed = (upNow ? kMaxSpeed : 0.0f) + (downNow ? -kMaxSpeed : 0.0f);

    float delta   = desiredSpeed - m_linearVel;
    float maxStep = m_accel * dt;
    delta         = glm::clamp(delta, -maxStep, maxStep);
    m_linearVel += delta;

    glm::vec3 forward = glm::vec3(std::sin(m_roverYaw), 0.0f, std::cos(m_roverYaw));
    m_roverPos += forward * (m_linearVel * dt);

    const glm::vec3 sampleForward = glm::vec3(std::sin(m_roverYaw), 0.0f, std::cos(m_roverYaw));
    float           sampleX       = m_roverPos.x + sampleForward.x * kSampleAhead;
    float           sampleZ       = m_roverPos.z + sampleForward.z * kSampleAhead;
    float           groundY       = Terrain::getTerrainHeight(sampleX, sampleZ, useProceduralTerrain);
    float           targetY       = groundY + m_roverRideHeight;
    float           deltaY        = glm::clamp(targetY - m_roverPos.y, -kMaxYStep, kMaxYStep);
    m_roverPos.y                  = glm::mix(m_roverPos.y, m_roverPos.y + deltaY, m_roverHeightSmooth);

    if (m_upPrev && !upNow)
        m_spinImpulse += kTapDistance;
    if (m_downPrev && !downNow)
        m_spinImpulse -= kTapDistance;

    m_upPrev   = upNow;
    m_downPrev = downNow;

    m_wheelAngularVel = m_linearVel / m_wheelRadius;
    m_roverEuler.y    = m_roverYaw;
}

void RoverController::updateMatrices(float dt)
{
    if (!m_roverMeshes)
        return;

    const float tapAngle = (m_wheelRadius > 0.0f) ? m_spinImpulse / m_wheelRadius : 0.0f;
    m_spinImpulse        = 0.0f;

    m_wheelAngle += m_wheelAngularVel * dt + tapAngle;

    m_roverRot             = glm::rotate(glm::mat4(1.0f), m_roverYaw, glm::vec3(0, 1, 0));
    const glm::mat4 Mrover = glm::translate(glm::mat4(1), m_roverPos) * m_roverRot * m_roverImportFix;

    for (size_t i = 0; i < m_partMatrices.size(); ++i)
        m_partMatrices[i] = Mrover;

    if (m_useHiearchicalTrans)
    {
        for (size_t i = 0; i < m_wheelIdx.size(); ++i)
        {
            const int wheelIdx = m_wheelIdx[i];
            const int tireIdx  = (i < m_tireIdx.size()) ? m_tireIdx[i] : -1;

            glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), -m_wheelAngle, glm::normalize(m_spinAxis[i]));
            glm::mat4 spin     = aboutPivot(m_spinPivot[i], rotation);

            if (wheelIdx >= 0 && static_cast<size_t>(wheelIdx) < m_partMatrices.size())
                m_partMatrices[wheelIdx] = Mrover * spin;
            if (tireIdx >= 0 && static_cast<size_t>(tireIdx) < m_partMatrices.size())
                m_partMatrices[tireIdx] = Mrover * spin;
        }
    }
}

glm::mat4 RoverController::aboutPivot(const glm::vec3& pivot, const glm::mat4& rotation)
{
    return glm::translate(glm::mat4(1.0f), pivot) * rotation * glm::translate(glm::mat4(1.0f), -pivot);
}

void RoverController::renderImGui()
{
    ImGui::Text("Hierarchical transformations");
    ImGui::Checkbox("Use hierarchical transformations", &m_useHiearchicalTrans);
}

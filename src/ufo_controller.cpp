#include "ufo_controller.h"

#include <framework/disable_all_warnings.h>
DISABLE_WARNINGS_PUSH()
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
DISABLE_WARNINGS_POP()

#include <imgui/imgui.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
constexpr int kPathSamples = 400;
}

UfoController::~UfoController()
{
    cleanup();
}

void UfoController::initialize()
{
    rebuildPath();
}

void UfoController::cleanup()
{
    if (m_pathVBO != 0)
    {
        glDeleteBuffers(1, &m_pathVBO);
        m_pathVBO = 0;
    }
    if (m_pathVAO != 0)
    {
        glDeleteVertexArrays(1, &m_pathVAO);
        m_pathVAO = 0;
    }
    m_pathVertexCount = 0;
}

void UfoController::catmullRomClosedToBeziers(const std::vector<glm::vec3>& points, std::vector<BezierSeg>& beziers,
                                              float tension)
{
    beziers.clear();
    if (points.size() < 3)
        return;

    const int n = static_cast<int>(points.size());
    for (int i = 0; i < n; ++i)
    {
        const glm::vec3& P0 = points[(i - 1 + n) % n];
        const glm::vec3& P1 = points[i];
        const glm::vec3& P2 = points[(i + 1) % n];
        const glm::vec3& P3 = points[(i + 2) % n];

        const float s = tension / 6.0f;
        BezierSeg   seg;
        seg.p0 = P1;
        seg.p3 = P2;
        seg.p1 = P1 + (P2 - P0) * s;
        seg.p2 = P2 - (P3 - P1) * s;

        beziers.push_back(seg);
    }
}

glm::mat4 UfoController::poseFromTangent(const glm::vec3& position, const glm::vec3& tangent)
{
    glm::vec3 forward = glm::normalize(tangent);
    glm::vec3 up      = glm::vec3(0, 1, 0);
    if (std::abs(glm::dot(forward, up)) > 0.95f)
        up = glm::vec3(0, 0, 1);

    glm::vec3 right = glm::normalize(glm::cross(forward, up));
    if (glm::dot(right, right) < 1e-12f)
        right = glm::vec3(1, 0, 0);
    glm::vec3 actualUp = glm::normalize(glm::cross(right, forward));

    glm::mat4 pose(1.0f);
    pose[0] = glm::vec4(right, 0);
    pose[1] = glm::vec4(actualUp, 0);
    pose[2] = glm::vec4(-forward, 0);
    pose[3] = glm::vec4(position, 1);
    return pose;
}

void UfoController::rebuildPath()
{
    using Vec3 = glm::vec3;

    int         segmentCount = std::max(3, m_segmentCount);
    m_segmentCount           = segmentCount;
    const float radius       = m_orbitRadius;
    const float height       = m_orbitHeight;
    const Vec3  center       = m_orbitCenter;

    std::vector<Vec3> controlPoints;
    controlPoints.reserve(segmentCount);
    for (int i = 0; i < segmentCount; ++i)
    {
        float angle = (2.0f * glm::pi<float>() * static_cast<float>(i)) / static_cast<float>(segmentCount);
        controlPoints.push_back(center + Vec3{radius * std::cos(angle), height, radius * std::sin(angle)});
    }

    std::vector<BezierSeg> segments;
    catmullRomClosedToBeziers(controlPoints, segments, 1.0f);

    m_ufoPath.segs   = std::move(segments);
    m_ufoPath.closed = true;
    m_ufoPath.rebuildLUT(kPathSamples);

    std::vector<glm::vec3> polyline;
    polyline.reserve(segmentCount * kPathSamples);
    for (size_t i = 0; i < m_ufoPath.lut.size(); ++i)
    {
        const auto& lutSegment = m_ufoPath.lut[i];
        const int   start      = (i == 0) ? 0 : 1;
        for (int k = start; k < static_cast<int>(lutSegment.size()); ++k)
            polyline.push_back(lutSegment[k].p);
    }

    if (m_pathVAO == 0)
        glGenVertexArrays(1, &m_pathVAO);
    if (m_pathVBO == 0)
        glGenBuffers(1, &m_pathVBO);

    glBindVertexArray(m_pathVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_pathVBO);
    glBufferData(GL_ARRAY_BUFFER, polyline.size() * sizeof(glm::vec3), polyline.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), static_cast<void*>(nullptr));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    m_pathVertexCount = static_cast<int>(polyline.size());

    if (m_mode == Mode::Follow)
        enableFollow();
}

void UfoController::enableFollow()
{
    if (m_ufoPath.totalLength() <= 0.0f)
        return;

    m_ufoS = m_ufoPath.nearestArcLength(m_ufoPos);
    m_mode = Mode::Follow;
    glm::vec3 position, tangent;
    m_ufoPath.sample(m_ufoS, position, tangent);
    m_ufoModel  = poseFromTangent(position, tangent);
    m_ufoPos    = position;
    m_lastSpeed = 0.0f;

    const float length   = m_ufoPath.totalLength();
    const float segCount = static_cast<float>(m_ufoPath.segs.size());
    m_ufoParam           = 0.0f;
    if (length > 0.0f && segCount > 0.0f)
    {
        m_ufoParam = (m_ufoS / length) * segCount;
        m_ufoParam = std::fmod(m_ufoParam, segCount);
        if (m_ufoParam < 0.0f)
            m_ufoParam += segCount;
    }
}

void UfoController::disableFollow()
{
    m_mode      = Mode::Free;
    m_lastSpeed = 0.0f;
}

void UfoController::update(float dt)
{
    if (m_mode != Mode::Follow)
    {
        m_lastSpeed = 0.0f;
        return;
    }

    const float length = m_ufoPath.totalLength();
    const auto& segs   = m_ufoPath.segs;
    if (length <= 0.0f || segs.empty())
    {
        m_lastSpeed = 0.0f;
        return;
    }

    const glm::vec3 prevPos = m_ufoPos;
    glm::vec3       position{0.0f}, tangent{0.0f};

    if (m_useConstantSpeed)
    {
        m_ufoS += m_ufoPathSpeed * dt;
        m_ufoS = std::fmod(m_ufoS, length);
        if (m_ufoS < 0.0f)
            m_ufoS += length;

        m_ufoPath.sample(m_ufoS, position, tangent);

        const float segCount = static_cast<float>(segs.size());
        if (segCount > 0.0f)
        {
            float param = (m_ufoS / length) * segCount;
            m_ufoParam  = std::fmod(param, segCount);
            if (m_ufoParam < 0.0f)
                m_ufoParam += segCount;
        }
    }
    else
    {
        const float segCount = static_cast<float>(segs.size());
        const float advance  = (length > 0.0f) ? ((m_ufoPathSpeed * dt) / length) * segCount : 0.0f;
        m_ufoParam += advance;
        m_ufoParam = std::fmod(m_ufoParam, segCount);
        if (m_ufoParam < 0.0f)
            m_ufoParam += segCount;

        int   segIdx = static_cast<int>(m_ufoParam);
        float localT = m_ufoParam - static_cast<float>(segIdx);
        if (segIdx >= static_cast<int>(segs.size()))
        {
            segIdx = 0;
            localT = 0.0f;
        }

        const BezierSeg& seg = segs[segIdx];
        position             = SmoothPath::eval(seg, localT);
        glm::vec3 rawTan     = SmoothPath::tangent(seg, localT);
        float     tanLen2    = glm::dot(rawTan, rawTan);
        tangent              = (tanLen2 > 0.0f) ? (rawTan / std::sqrt(tanLen2)) : glm::vec3(0.0f, 1.0f, 0.0f);

        m_ufoS = m_ufoPath.nearestArcLength(position);
    }

    m_ufoModel = poseFromTangent(position, tangent);
    if (dt > 0.0f)
        m_lastSpeed = glm::length(position - prevPos) / dt;
    else
        m_lastSpeed = 0.0f;
    m_ufoPos = position;
}

void UfoController::renderPath(Shader& shader, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix)
{
    if (!m_drawPath || m_pathVAO == 0 || m_pathVertexCount <= 0)
        return;

    shader.bind();
    glm::mat4 mvp = projectionMatrix * viewMatrix;
    glUniformMatrix4fv(shader.getUniformLocation("uMVP"), 1, GL_FALSE, glm::value_ptr(mvp));
    glUniform3f(shader.getUniformLocation("uColor"), 1.0f, 0.3f, 0.1f);

    glBindVertexArray(m_pathVAO);
    glLineWidth(2.0f);
    glDrawArrays(GL_LINE_STRIP, 0, m_pathVertexCount);
    glBindVertexArray(0);
}

void UfoController::renderImGui()
{
    ImGui::Text("Smooth Path (UFO)");
    ImGui::Checkbox("Draw path", &m_drawPath);
    ImGui::SliderFloat("Path speed", &m_ufoPathSpeed, 0.0f, 15.0f);
    ImGui::Text("Arc length s: %.2f / %.2f", m_ufoS, m_ufoPath.totalLength());
    ImGui::Text("Bezier param: %.2f", m_ufoParam);
    ImGui::Text("Instant speed: %.2f", m_lastSpeed);
    int segmentCount = m_segmentCount;
    if (ImGui::SliderInt("Bezier segments", &segmentCount, 3, 64))
    {
        if (segmentCount != m_segmentCount)
        {
            m_segmentCount = segmentCount;
            rebuildPath();
        }
    }
    bool constantSpeed = m_useConstantSpeed;
    if (ImGui::Checkbox("Constant speed", &constantSpeed))
    {
        if (constantSpeed)
        {
            if (m_ufoPath.totalLength() > 0.0f)
                m_ufoS = m_ufoPath.nearestArcLength(m_ufoPos);
        }
        else
        {
            const float segCount = static_cast<float>(m_ufoPath.segs.size());
            const float length   = m_ufoPath.totalLength();
            if (segCount > 0.0f && length > 0.0f)
            {
                m_ufoParam = (m_ufoS / length) * segCount;
                m_ufoParam = std::fmod(m_ufoParam, segCount);
                if (m_ufoParam < 0.0f)
                    m_ufoParam += segCount;
            }
            else
            {
                m_ufoParam = 0.0f;
            }
        }
        m_useConstantSpeed = constantSpeed;
    }
    ImGui::DragFloat3("Orbit center", &m_orbitCenter[0], 0.1f);
    ImGui::DragFloat("Orbit radius", &m_orbitRadius, 0.1f, 1.0f, 100.0f);
    ImGui::DragFloat("Orbit height", &m_orbitHeight, 0.05f, -10.0f, 10.0f);
    if (ImGui::Button("Rebuild path"))
        rebuildPath();

    bool follow = (m_mode == Mode::Follow);
    if (ImGui::Checkbox("UFO follows path", &follow))
    {
        if (follow)
            enableFollow();
        else
            disableFollow();
    }
}

#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include <vector>

struct BezierSeg
{
    glm::vec3 p0, p1, p2, p3;
};

struct Sample
{
    float     t;
    float     s;
    glm::vec3 p;
    glm::vec3 tan;
};

struct SmoothPath
{
    std::vector<BezierSeg>           segs;
    std::vector<std::vector<Sample>> lut;
    float                            totalLen = 0.0f;
    bool                             closed   = true;

    static glm::vec3 eval(const BezierSeg& b, float t)
    {
        float u = 1.f - t;
        return u * u * u * b.p0 + 3.f * u * u * t * b.p1 + 3.f * u * t * t * b.p2 + t * t * t * b.p3;
    }
    static glm::vec3 tangent(const BezierSeg& b, float t)
    {
        float     u = 1.f - t;
        glm::vec3 d = 3.f * (u * u * (b.p1 - b.p0) + 2.f * u * t * (b.p2 - b.p1) + t * t * (b.p3 - b.p2));
        if (glm::dot(d, d) < 1e-12f)
        {
            const float dt = 1e-3f;
            float       t0 = glm::clamp(t - dt, 0.f, 1.f);
            float       t1 = glm::clamp(t + dt, 0.f, 1.f);
            d              = eval(b, t1) - eval(b, t0);
        }
        return d;
    }

   private:
    static glm::vec3 b1(const BezierSeg& b) { return b.p1; }

   public:
    float totalLength() const { return totalLen; }

    void rebuildLUT(int spp = 200)
    {
        lut.clear();
        lut.resize(segs.size());
        totalLen = 0.f;
        for (size_t i = 0; i < segs.size(); ++i)
        {
            const auto& b = segs[i];
            auto&       L = lut[i];
            L.resize(spp + 1);
            glm::vec3 prev = eval(b, 0.f);
            float     s    = 0.f;
            for (int k = 0; k <= spp; ++k)
            {
                float     t = float(k) / spp;
                glm::vec3 p = eval(b, t);
                if (k > 0)
                    s += glm::length(p - prev);
                glm::vec3 tan = glm::normalize(
                    3.f
                    * ((1 - t) * (1 - t) * (b.p1 - b.p0) + 2 * (1 - t) * t * (b.p2 - b.p1) + t * t * (b.p3 - b.p2)));
                L[k] = {t, s, p, tan};
                prev = p;
            }
            totalLen += s;
        }
    }

    void sample(float sQuery, glm::vec3& p, glm::vec3& tan) const
    {
        if (segs.empty())
        {
            p = tan = glm::vec3(0);
            return;
        }

        float s = fmodf(sQuery, totalLen);
        if (s < 0)
            s += totalLen;

        for (size_t i = 0; i < segs.size(); ++i)
        {
            const auto& L      = lut[i];
            const float segLen = L.back().s;

            if (s <= segLen || i == segs.size() - 1)
            {
                int lo = 0, hi = int(L.size()) - 1;
                while (hi - lo > 1)
                {
                    int mid = (lo + hi) / 2;
                    (L[mid].s < s) ? lo = mid : hi = mid;
                }

                const float      t0 = L[lo].t, t1 = L[hi].t;
                const float      s0 = L[lo].s, s1 = L[hi].s;
                const BezierSeg& seg = segs[i];

                float a = (s1 > s0) ? (s - s0) / (s1 - s0) : 0.f;
                float t = (1.f - a) * t0 + a * t1;

                const float targetLocal = s;
                for (int it = 0; it < 3; ++it)
                {
                    float F  = arcLenGL5(seg, 0.f, t) - targetLocal;
                    float dF = speed(seg, t);
                    if (dF <= 1e-6f)
                        break;
                    t -= F / dF;
                    t = glm::clamp(t, 0.f, 1.f);
                }

                p   = eval(seg, t);
                tan = glm::normalize(tangent(seg, t));
                return;
            }

            s -= segLen;
        }

        p = tan = glm::vec3(0);
    }

    static float speed(const BezierSeg& b, float t)
    {
        float     u = 1.f - t;
        glm::vec3 d = 3.f * (u * u * (b.p1 - b.p0) + 2.f * u * t * (b.p2 - b.p1) + t * t * (b.p3 - b.p2));
        return glm::length(d);
    }

    static float arcLenGL5(const BezierSeg& seg, float a, float b)
    {
        static const float x[] = {0.0f, 0.5384693101f, 0.9061798459f};
        static const float w[] = {0.5688888889f, 0.4786286705f, 0.2369268851f};
        const float        m   = 0.5f * (a + b);
        const float        h   = 0.5f * (b - a);
        float              S   = w[0] * speed(seg, m);
        S += w[1] * (speed(seg, m - h * x[1]) + speed(seg, m + h * x[1]));
        S += w[2] * (speed(seg, m - h * x[2]) + speed(seg, m + h * x[2]));
        return h * S;
    }

    float nearestArcLength(const glm::vec3& q) const
    {
        float bestS = 0.f, bestD = 1e30f, acc = 0.f;
        for (size_t i = 0; i < lut.size(); ++i)
        {
            const auto& L = lut[i];
            for (size_t k = 1; k < L.size(); ++k)
            {
                const glm::vec3 a = L[k - 1].p, b = L[k].p;
                glm::vec3       ab  = b - a;
                float           ab2 = glm::dot(ab, ab);
                float           t   = ab2 > 0 ? glm::clamp(glm::dot(q - a, ab) / ab2, 0.f, 1.f) : 0.f;
                glm::vec3       v   = a + t * ab;
                float           d2  = glm::dot(q - v, q - v);
                if (d2 < bestD)
                {
                    bestD = d2;
                    bestS = acc + glm::mix(L[k - 1].s, L[k].s, t);
                }
            }
            acc += L.back().s;
        }
        return bestS;
    }
};

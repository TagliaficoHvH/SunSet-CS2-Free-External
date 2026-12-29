#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

#include "vischeck.h"
#include "clip_tris_ancient.h"
#include <cmath>
#include <algorithm>
#include <limits>
#include <iostream>

namespace vischeck {

constexpr size_t LEAF_THRESHOLD = 32;

// Quantized triangle centroid key (1u grid) matching the offline generator.
// Used to recognize the exact clip-volume faces embedded in ancient's world
// mesh so projectile raycasts can skip them without touching real geometry.
static unsigned long long ClipTriKey(const TriangleCombined& t) {
    float cx = (t.v0.x + t.v1.x + t.v2.x) * (1.0f / 3.0f);
    float cy = (t.v0.y + t.v1.y + t.v2.y) * (1.0f / 3.0f);
    float cz = (t.v0.z + t.v1.z + t.v2.z) * (1.0f / 3.0f);
    auto q = [](float v) -> unsigned long long {
        long qv = std::lround(v) + 32768L;
        if (qv < 0) qv = 0;
        if (qv > 65535) qv = 65535;
        return static_cast<unsigned long long>(qv);
    };
    return (q(cx) << 32) | (q(cy) << 16) | q(cz);
}

VisCheck::VisCheck(const std::string& optimizedGeometryFile) {
    Load(optimizedGeometryFile);
}

bool VisCheck::Load(const std::string& optimizedGeometryFile) {
    Clear();
    if (!geometry.LoadFromFile(optimizedGeometryFile)) {
        return false;
    }
    // Ancient's world mesh embeds invisible clip volumes as mid-size tris.
    // Load the precomputed centroid table so raycasts can skip exactly those.
    clipTriKeys.clear();
    if (optimizedGeometryFile.find("ancient") != std::string::npos) {
        clipTriKeys.assign(kAncientClipTriKeys,
                           kAncientClipTriKeys + kAncientClipTriKeysCount);
    }
    // Flatten every mesh into one triangle soup and build a SINGLE BVH.
    // Each tri keeps its source mesh index so the raycast can apply the
    // per-mesh skip rules — one traversal per query instead of one per mesh.
    size_t totalTris = 0;
    for (auto& mesh : geometry.meshes) totalTris += mesh.size();
    if (totalTris == 0) return false;

    std::vector<TriangleCombined> all;
    all.reserve(totalTris);
    for (size_t i = 0; i < geometry.meshes.size(); ++i) {
        for (auto& t : geometry.meshes[i]) {
            t.mesh = static_cast<int>(i);
            t.ComputeMaxEdgeSq();
            all.push_back(t);
        }
    }
    // The tris now live in the BVH leaves — drop the source copy (~57MB on
    // cache-sized maps) instead of keeping geometry duplicated in RAM.
    geometry.meshes.clear();

    bvhRoot = BuildBVH(all, 0, all.size());
    return bvhRoot != nullptr;
}

void VisCheck::Clear() {
    bvhRoot.reset();
    clipTriKeys.clear();
    geometry.meshes.clear();
}

std::unique_ptr<BVHNode> VisCheck::BuildBVH(std::vector<TriangleCombined>& tris, size_t start, size_t end) {
    auto node = std::make_unique<BVHNode>();
    size_t count = end - start;
    if (count == 0) return node;

    AABB bounds = tris[start].ComputeAABB();
    for (size_t i = start + 1; i < end; ++i) {
        AABB triAABB = tris[i].ComputeAABB();
        bounds.min.x = (std::min)(bounds.min.x, triAABB.min.x);
        bounds.min.y = (std::min)(bounds.min.y, triAABB.min.y);
        bounds.min.z = (std::min)(bounds.min.z, triAABB.min.z);
        bounds.max.x = (std::max)(bounds.max.x, triAABB.max.x);
        bounds.max.y = (std::max)(bounds.max.y, triAABB.max.y);
        bounds.max.z = (std::max)(bounds.max.z, triAABB.max.z);
    }
    node->bounds = bounds;

    if (count <= LEAF_THRESHOLD) {
        node->triangles.assign(tris.begin() + start, tris.begin() + end);
        return node;
    }

    // Split along longest axis using linear-time median partition (O(N))
    Vector3 diff = bounds.max - bounds.min;
    int axis = (diff.x > diff.y && diff.x > diff.z) ? 0 : ((diff.y > diff.z) ? 1 : 2);

    size_t mid = start + count / 2;
    std::nth_element(tris.begin() + start, tris.begin() + mid, tris.begin() + end,
        [axis](const TriangleCombined& a, const TriangleCombined& b) {
            float ca = (axis == 0) ? (a.v0.x + a.v1.x + a.v2.x) :
                       (axis == 1) ? (a.v0.y + a.v1.y + a.v2.y) :
                                     (a.v0.z + a.v1.z + a.v2.z);
            float cb = (axis == 0) ? (b.v0.x + b.v1.x + b.v2.x) :
                       (axis == 1) ? (b.v0.y + b.v1.y + b.v2.y) :
                                     (b.v0.z + b.v1.z + b.v2.z);
            return ca < cb;
        });

    node->left = BuildBVH(tris, start, mid);
    node->right = BuildBVH(tris, mid, end);

    return node;
}

bool VisCheck::IntersectBVH(const BVHNode* node, const Vector3& rayOrigin, const Vector3& rayDir,
                            float maxDistance, float& hitDistance,
                            const TriangleCombined** hitTriangle,
                            const unsigned char* skipModes,
                            float edgeSqLimit,
                            const std::vector<unsigned long long>* clipKeys) {
    if (!node || !node->bounds.RayIntersects(rayOrigin, rayDir)) {
        return false;
    }

    bool hit = false;
    if (node->IsLeaf()) {
        for (const auto& tri : node->triangles) {
            float t;
            if (!RayIntersectsTriangle(rayOrigin, rayDir, tri, t))
                continue;
            // Per-mesh skip rules, applied per triangle via its source index:
            //   mode 1 = whole mesh is clip/skybox -> ignore
            //   mode 2 = edge-filter -> ignore only tris longer than the limit
            if (skipModes && tri.mesh >= 0 && tri.mesh < 256) {
                unsigned char mode = skipModes[tri.mesh];
                if (mode == 1)
                    continue;
                if (mode == 2 && tri.maxEdgeSq > edgeSqLimit)
                    continue;
            }
            // Known clip-volume faces (Ancient): skip by centroid key.
            if (clipKeys && !clipKeys->empty() &&
                std::binary_search(clipKeys->begin(), clipKeys->end(), ClipTriKey(tri)))
                continue;
            if (t > 0.001f && t < maxDistance && t < hitDistance) {
                hitDistance = t;
                hit = true;
                if (hitTriangle)
                    *hitTriangle = &tri;
            }
        }
    }
    else {
        if (node->left) {
            hit |= IntersectBVH(node->left.get(), rayOrigin, rayDir, maxDistance, hitDistance, hitTriangle, skipModes, edgeSqLimit, clipKeys);
        }
        if (node->right) {
            hit |= IntersectBVH(node->right.get(), rayOrigin, rayDir, maxDistance, hitDistance, hitTriangle, skipModes, edgeSqLimit, clipKeys);
        }
    }
    return hit;
}

bool VisCheck::IsPointVisible(const Vector3& point1, const Vector3& point2) const {
    if (!bvhRoot) {
        return true; // No map geometry loaded
    }

    if (!std::isfinite(point1.x) || !std::isfinite(point1.y) || !std::isfinite(point1.z) ||
        !std::isfinite(point2.x) || !std::isfinite(point2.y) || !std::isfinite(point2.z)) {
        return false;
    }

    Vector3 rayDir = { point2.x - point1.x, point2.y - point1.y, point2.z - point1.z };
    float distanceSq = rayDir.dot(rayDir);
    if (distanceSq < 1e-4f || !std::isfinite(distanceSq)) {
        return true;
    }

    float distance = std::sqrt(distanceSq);
    if (distance < 1e-4f || !std::isfinite(distance)) {
        return true;
    }

    const float margin = (std::max)(6.0f, distance * 0.04f);

    // Raycast already skips thin see-through panels (fences/railings), so a
    // hit here means real blocking geometry.
    float hitDistance = 0.0f;
    if (Raycast(point1, rayDir, distance, hitDistance, nullptr)) {
        if (hitDistance < distance - margin && hitDistance > 2.0f) {
            return false;
        }
    }
    return true;
}

bool VisCheck::RayIntersectsTriangle(const Vector3& rayOrigin, const Vector3& rayDir, const TriangleCombined& triangle, float& t) {
    constexpr float EPSILON = 1e-7f;

    Vector3 edge1 = triangle.v1 - triangle.v0;
    Vector3 edge2 = triangle.v2 - triangle.v0;
    Vector3 h = rayDir.cross(edge2);
    float a = edge1.dot(h);

    if (a > -EPSILON && a < EPSILON)
        return false;

    float f = 1.0f / a;
    Vector3 s = rayOrigin - triangle.v0;
    float u = f * s.dot(h);

    if (u < 0.0f || u > 1.0f)
        return false;

    Vector3 q = s.cross(edge1);
    float v = f * rayDir.dot(q);

    if (v < 0.0f || u + v > 1.0f)
        return false;

    t = f * edge2.dot(q);

    return (t > EPSILON);
}

bool VisCheck::Raycast(const Vector3& rayOrigin, const Vector3& rayDir, float maxDistance,
                       float& hitDistance, Vector3* hitNormal, int* hitMesh,
                       unsigned long long skipMeshMask, float clipEdgeMin) const {
    if (!bvhRoot) {
        return false;
    }

    if (!std::isfinite(rayOrigin.x) || !std::isfinite(rayOrigin.y) || !std::isfinite(rayOrigin.z) ||
        !std::isfinite(rayDir.x) || !std::isfinite(rayDir.y) || !std::isfinite(rayDir.z) ||
        !std::isfinite(maxDistance) || maxDistance <= 0.0f) {
        return false;
    }

    float dirLen = std::sqrt(rayDir.dot(rayDir));
    if (dirLen < 1e-6f || !std::isfinite(dirLen)) {
        return false;
    }

    Vector3 dir = { rayDir.x / dirLen, rayDir.y / dirLen, rayDir.z / dirLen };

    // Thin see-through panels (chain-link fences, railings) exist in the
    // collision mesh but bullets/vision pass through them in game. They show
    // up as TWO closely-spaced surfaces with (near-)opposing normals, so we
    // skip any hit that has a matching back-face within PANEL_THICKNESS.
    // Kept small on purpose: crates and wood walls are also thin double-face
    // panels — a large threshold made projectiles pass through them.
    constexpr float PANEL_THICKNESS = 6.0f;
    constexpr float PANEL_NORMAL_DOT = 0.5f; // |dot(n1,n2)| above this = parallel faces
    constexpr int MAX_PANEL_SKIPS = 4;

    auto triNormal = [](const TriangleCombined& tri) -> Vector3 {
        Vector3 e1 = tri.v1 - tri.v0;
        Vector3 e2 = tri.v2 - tri.v0;
        Vector3 n = e1.cross(e2);
        float len = std::sqrt(n.dot(n));
        if (len > 1e-6f) return Vector3(n.x / len, n.y / len, n.z / len);
        return Vector3(0.0f, 0.0f, 1.0f);
    };

    // Per-mesh skip rules -> per-tri lookup table for the unified BVH.
    //   mode 1 = whole mesh is clip/skybox -> ignore
    //   mode 2 = edge-filter -> ignore tris longer than clipEdgeMin
    unsigned char skipModes[256] = {};
    float edgeSqLimit = 0.0f;
    if (skipMeshMask) {
        for (int i = 0; i < 64 && i < 256; ++i) {
            if (skipMeshMask & (1ull << i))
                skipModes[i] = 1;
        }
        for (int i = 0; i < 32; ++i) {
            if (clipEdgeMin > 0.0f && (skipMeshMask & (1ull << (i + 32))) && skipModes[i] == 0) {
                skipModes[i] = 2;
                edgeSqLimit = clipEdgeMin * clipEdgeMin;
            }
        }
    }
    const std::vector<unsigned long long>* keys =
        clipTriKeys.empty() ? nullptr : &clipTriKeys;

    auto closestHit = [&](const Vector3& origin, float range,
                          float& outDist, const TriangleCombined*& outTri,
                          int* outMesh = nullptr) -> bool {
        outDist = (std::numeric_limits<float>::max)();
        outTri = nullptr;
        float d = (std::numeric_limits<float>::max)();
        const TriangleCombined* t = nullptr;
        IntersectBVH(bvhRoot.get(), origin, dir, range, d, &t, skipModes, edgeSqLimit, keys);
        if (t && d < outDist) {
            outDist = d;
            outTri = t;
        }
        if (outMesh) *outMesh = (outTri && outTri->mesh >= 0) ? outTri->mesh : -1;
        return outTri != nullptr && outDist < range;
    };

    float consumed = 0.0f;
    Vector3 origin = rayOrigin;
    float remaining = maxDistance;
    int solidMesh = -1;

    for (int skip = 0; skip <= MAX_PANEL_SKIPS; ++skip) {
        float localHit = 0.0f;
        const TriangleCombined* tri = nullptr;
        int localMesh = -1;
        if (!closestHit(origin, remaining, localHit, tri, &localMesh)) {
            return false; // nothing solid left along the ray
        }
        solidMesh = localMesh;

        Vector3 normal = triNormal(*tri);

        // Probe just past the hit for the panel's back-face. Only vertical
        // surfaces qualify: floors/roofs are also thin two-sided slabs, and
        // skipping them would let rays and projectiles fall through the map.
        const bool verticalSurface = std::fabs(normal.z) < 0.6f;
        if (verticalSurface && skip < MAX_PANEL_SKIPS) {
            float probeStart = localHit + 1.0f;
            float probeRange = (std::min)(PANEL_THICKNESS, remaining - probeStart);
            if (probeRange > 0.5f) {
                Vector3 probeOrigin = origin + (dir * probeStart);
                float backHit = 0.0f;
                const TriangleCombined* backTri = nullptr;
                if (closestHit(probeOrigin, probeRange, backHit, backTri, nullptr)) {
                    Vector3 backNormal = triNormal(*backTri);
                    float d = normal.dot(backNormal);
                    if (d > PANEL_NORMAL_DOT || d < -PANEL_NORMAL_DOT) {
                        // Thin panel: skip past its back-face and keep looking.
                        float skipDist = probeStart + backHit + 1.0f;
                        consumed += skipDist;
                        remaining = maxDistance - consumed;
                        if (remaining <= 0.5f) return false;
                        origin = origin + (dir * skipDist);
                        continue;
                    }
                }
            }
        }

        // Solid hit.
        hitDistance = consumed + localHit;
        if (hitNormal) {
            *hitNormal = normal;
        }
        if (hitMesh) {
            *hitMesh = solidMesh;
        }
        return true;
    }

    return false;
}

} // namespace vischeck

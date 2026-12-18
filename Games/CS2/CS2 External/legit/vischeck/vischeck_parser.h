#pragma once

#include <vector>
#include <string>
#include "vischeck_math.h"

namespace vischeck {

class Parser
{
private:
    std::string DataPath;

    std::vector<std::vector<Triangle>> TrianglesList;
    std::vector<std::vector<Vector3>> VerticesList;
    std::vector<std::vector<TriangleCombined>> CombinedList;

    std::vector<std::vector<Triangle>> GetTriangles();
    std::vector<std::vector<Vector3>> GetVertices();

    template<typename T>
    std::vector<T> ParseElements(const unsigned char* data, size_t dataSize);

    template<typename T>
    std::vector<std::vector<T>> ParseSectionFromFile(const std::string& filePath, const std::string& sectionName);

    std::vector<TriangleCombined> ParseHullBounds(const std::string& filePath);

    void fetchTriangles() {
        TrianglesList = GetTriangles();
    }

    void fetchVertices() {
        VerticesList = GetVertices();
    }

public:
    Parser(const std::string& path);

    const std::vector<std::vector<TriangleCombined>>& GetCombinedList() const {
        return CombinedList;
    }
};

} // namespace vischeck

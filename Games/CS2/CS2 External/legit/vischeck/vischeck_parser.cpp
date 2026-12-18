#include "vischeck_parser.h"
#include <sstream>
#include <fstream>
#include <vector>
#include <algorithm>
#include <iterator>
#include <cctype>
#include <cstring>
#include <thread>

namespace vischeck {

static inline int HexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::vector<unsigned char> FastHexStringToBytes(const std::string& hex) {
    std::vector<unsigned char> bytes;
    bytes.reserve(hex.length() / 2);

    int high = -1;
    for (char c : hex) {
        int val = HexDigit(c);
        if (val < 0) continue;
        if (high < 0) {
            high = val;
        } else {
            bytes.push_back(static_cast<unsigned char>((high << 4) | val));
            high = -1;
        }
    }
    return bytes;
}

Parser::Parser(const std::string& path) : DataPath(path) {
    std::thread trianglesThread(&Parser::fetchTriangles, this);
    std::thread verticesThread(&Parser::fetchVertices, this);

    trianglesThread.join();
    verticesThread.join();

    size_t count = std::min(TrianglesList.size(), VerticesList.size());
    for (size_t i = 0; i < count; ++i) {
        const std::vector<Triangle>& triangles = TrianglesList[i];
        const std::vector<Vector3>& vertices = VerticesList[i];

        std::vector<TriangleCombined> Combined;

        for (const Triangle& triangle : triangles) {
            if (triangle.a >= 0 && static_cast<size_t>(triangle.a) < vertices.size() &&
                triangle.b >= 0 && static_cast<size_t>(triangle.b) < vertices.size() &&
                triangle.c >= 0 && static_cast<size_t>(triangle.c) < vertices.size()) {
                TriangleCombined t;
                t.v0 = vertices[triangle.a];
                t.v1 = vertices[triangle.b];
                t.v2 = vertices[triangle.c];
                Combined.push_back(t);
            }
        }

        CombinedList.push_back(Combined);
    }

    auto hullTris = ParseHullBounds(DataPath);
    if (!hullTris.empty()) {
        CombinedList.push_back(std::move(hullTris));
    }
}

template<typename T>
std::vector<T> Parser::ParseElements(const unsigned char* data, size_t dataSize) {
    std::vector<T> elements;
    size_t elementSize = sizeof(T);
    elements.reserve(dataSize / elementSize);

    for (size_t i = 0; i + elementSize <= dataSize; i += elementSize) {
        T element;
        std::memcpy(&element, data + i, elementSize);
        elements.push_back(element);
    }

    return elements;
}

template<typename T>
std::vector<std::vector<T>> Parser::ParseSectionFromFile(const std::string& filePath, const std::string& sectionName) {
    std::vector<std::vector<T>> elementsLists;
    std::ifstream file(filePath);
    if (!file.is_open()) return elementsLists;

    std::string line;
    bool inMeshSection = false;

    while (std::getline(file, line)) {
        if (!inMeshSection) {
            if (line.find("m_meshes") != std::string::npos) {
                inMeshSection = true;
            }
            continue;
        }

        if (line.find(sectionName) != std::string::npos) {
            std::string hexData;
            size_t bracketPos = line.find("#[");
            if (bracketPos != std::string::npos) {
                std::string after = line.substr(bracketPos + 2);
                size_t endPos = after.find(']');
                if (endPos != std::string::npos) {
                    hexData = after.substr(0, endPos);
                } else {
                    hexData = after;
                    while (std::getline(file, line)) {
                        size_t p = line.find(']');
                        if (p != std::string::npos) {
                            hexData.append(line.substr(0, p));
                            break;
                        } else {
                            hexData.append(line);
                        }
                    }
                }
            } else {
                while (std::getline(file, line)) {
                    bracketPos = line.find("#[");
                    if (bracketPos != std::string::npos) {
                        std::string after = line.substr(bracketPos + 2);
                        size_t endPos = after.find(']');
                        if (endPos != std::string::npos) {
                            hexData = after.substr(0, endPos);
                        } else {
                            hexData = after;
                            while (std::getline(file, line)) {
                                size_t p = line.find(']');
                                if (p != std::string::npos) {
                                    hexData.append(line.substr(0, p));
                                    break;
                                } else {
                                    hexData.append(line);
                                }
                            }
                        }
                        break;
                    } else if (!line.empty() && line.find_first_not_of(" \t\r\n") != std::string::npos) {
                        break;
                    }
                }
            }

            if (!hexData.empty()) {
                auto bytes = FastHexStringToBytes(hexData);
                auto parsedElements = ParseElements<T>(bytes.data(), bytes.size());
                elementsLists.push_back(std::move(parsedElements));
            }
        }
    }

    return elementsLists;
}

std::vector<std::vector<Triangle>> Parser::GetTriangles() {
    return ParseSectionFromFile<Triangle>(DataPath, "m_Triangles");
}

std::vector<std::vector<Vector3>> Parser::GetVertices() {
    return ParseSectionFromFile<Vector3>(DataPath, "m_Vertices");
}

std::vector<TriangleCombined> Parser::ParseHullBounds(const std::string& filePath) {
    std::vector<TriangleCombined> hullTris;
    std::ifstream file(filePath);
    if (!file.is_open()) return hullTris;

    std::string line;
    bool inBounds = false;
    float minX = 0.0f, minY = 0.0f, minZ = 0.0f;
    float maxX = 0.0f, maxY = 0.0f, maxZ = 0.0f;
    bool hasMin = false, hasMax = false;

    while (std::getline(file, line)) {
        if (line.find("m_meshes") != std::string::npos) {
            break;
        }

        if (line.find("m_Bounds") != std::string::npos) {
            inBounds = true;
            hasMin = false;
            hasMax = false;
        }

        if (inBounds) {
            if (line.find("m_vMinBounds") != std::string::npos) {
                size_t b1 = line.find('[');
                size_t b2 = line.find(']');
                if (b1 != std::string::npos && b2 != std::string::npos && b2 > b1) {
                    std::string nums = line.substr(b1 + 1, b2 - b1 - 1);
                    std::replace(nums.begin(), nums.end(), ',', ' ');
                    std::istringstream ss(nums);
                    if (ss >> minX >> minY >> minZ) {
                        hasMin = true;
                    }
                }
            } else if (line.find("m_vMaxBounds") != std::string::npos) {
                size_t b1 = line.find('[');
                size_t b2 = line.find(']');
                if (b1 != std::string::npos && b2 != std::string::npos && b2 > b1) {
                    std::string nums = line.substr(b1 + 1, b2 - b1 - 1);
                    std::replace(nums.begin(), nums.end(), ',', ' ');
                    std::istringstream ss(nums);
                    if (ss >> maxX >> maxY >> maxZ) {
                        hasMax = true;
                    }
                }
            }

            if (hasMin && hasMax) {
                inBounds = false;
                hasMin = false;
                hasMax = false;

                Vector3 c0(minX, minY, minZ), c1(maxX, minY, minZ), c2(maxX, maxY, minZ), c3(minX, maxY, minZ);
                Vector3 c4(minX, minY, maxZ), c5(maxX, minY, maxZ), c6(maxX, maxY, maxZ), c7(minX, maxY, maxZ);

                hullTris.push_back({ c0, c2, c1 }); hullTris.push_back({ c0, c3, c2 });
                hullTris.push_back({ c4, c5, c6 }); hullTris.push_back({ c4, c6, c7 });
                hullTris.push_back({ c0, c1, c5 }); hullTris.push_back({ c0, c5, c4 });
                hullTris.push_back({ c3, c6, c2 }); hullTris.push_back({ c3, c7, c6 });
                hullTris.push_back({ c0, c4, c7 }); hullTris.push_back({ c0, c7, c3 });
                hullTris.push_back({ c1, c2, c6 }); hullTris.push_back({ c1, c6, c5 });
            }
        }
    }
    return hullTris;
}

} // namespace vischeck

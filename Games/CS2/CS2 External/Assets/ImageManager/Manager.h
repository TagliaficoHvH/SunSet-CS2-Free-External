#pragma once
#include <d3d11.h>
#include "../../ImGui/imgui.h"

class ImageRender {
public:
    ImageRender();
    ~ImageRender();

    bool LoadFromMemory(ID3D11Device* device, const unsigned char* data, size_t dataSize, int width, int height);
    void RenderInSquare(ImDrawList* draw, ImVec2 squarePos, ImVec2 squareSize, ImVec4 backgroundColor, float rounding = 12.0f, float imageScale = 1.0f);
    void Release();

    bool IsLoaded() const { return texture != nullptr; }

private:
    ID3D11ShaderResourceView* texture;
    float aspectRatio;
    int imageWidth;
    int imageHeight;

    ImVec2 CalculateFittedSize(ImVec2 containerSize);
};

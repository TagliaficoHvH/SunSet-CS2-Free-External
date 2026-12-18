#include <d3d11.h>

#include "Manager.h"
#include "../Bytes/Bytesa.h"

#define STB_IMAGE_IMPLEMENTATION
#include "../../cs/stb_image.h"



ImageRender::ImageRender() : texture(nullptr), aspectRatio(1.0f), imageWidth(0), imageHeight(0) {}
ImageRender::~ImageRender() {
    Release();
}

bool ImageRender::LoadFromMemory(ID3D11Device* device, const unsigned char* data, size_t dataSize, int width, int height) {
    if (!device || !data) return false;

    int channels;
    unsigned char* image_data = stbi_load_from_memory(data, dataSize, &imageWidth, &imageHeight, &channels, 4);

    if (!image_data) return false;

    aspectRatio = (float)imageWidth / (float)imageHeight;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = imageWidth;
    desc.Height = imageHeight;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA subResource = {};
    subResource.pSysMem = image_data;
    subResource.SysMemPitch = desc.Width * 4;

    ID3D11Texture2D* pTexture = nullptr;
    HRESULT hr = device->CreateTexture2D(&desc, &subResource, &pTexture);

    if (FAILED(hr)) {
        stbi_image_free(image_data);
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;

    hr = device->CreateShaderResourceView(pTexture, &srvDesc, &texture);
    pTexture->Release();
    stbi_image_free(image_data);

    return SUCCEEDED(hr);
}

ImVec2 ImageRender::CalculateFittedSize(ImVec2 containerSize) {
    float containerAspect = containerSize.x / containerSize.y;
    ImVec2 result;

    if (aspectRatio > containerAspect) {
        // Image is wider - fit to width
        result.x = containerSize.x;
        result.y = containerSize.x / aspectRatio;
    }
    else {
        // Image is taller - fit to height
        result.y = containerSize.y;
        result.x = containerSize.y * aspectRatio;
    }

    return result;
}

void ImageRender::RenderInSquare(ImDrawList* draw, ImVec2 squarePos, ImVec2 squareSize, ImVec4 backgroundColor, float rounding, float imageScale) {
    if (!texture || !draw) return;



    //render for a square
    //draw->AddRectFilled(squarePos,
    //    ImVec2(squarePos.x + squareSize.x, squarePos.y + squareSize.y),
    //    ImGui::ColorConvertFloat4ToU32(backgroundColor),
    //    rounding);

    ImVec2 imageSize = CalculateFittedSize(squareSize);

    imageSize.x *= imageScale;
    imageSize.y *= imageScale;

    ImVec2 imagePos = ImVec2(
        squarePos.x + (squareSize.x - imageSize.x) * 0.5f,
        squarePos.y + (squareSize.y - imageSize.y) * 0.5f
    );

    draw->AddImage((void*)texture,
        imagePos,
        ImVec2(imagePos.x + imageSize.x, imagePos.y + imageSize.y),
        ImVec2(0, 0),
        ImVec2(1, 1));
}

void ImageRender::Release() {
    if (texture) {
        texture->Release();
        texture = nullptr;
    }
}

#include "ImageLoader.h"

#include <Windows.h>
#include <wininet.h>
#include <vector>
#include <stdexcept>
#include <memory>
#include <d3d11.h>

#define STB_IMAGE_IMPLEMENTATION
#include "../../vendor/stb_image.h"

#pragma comment(lib, "wininet.lib")

#define MAX_FILESIZE_TO_READ 4096

ImageLoader::ImageLoader(ID3D11Device* dx_device, string_t image_url) : m_image(nullptr)
{
	initialize(dx_device, image_url);
}

ImageLoader::ImageLoader(ID3D11Device* dx_device, const unsigned char* data, size_t size, bool grayscale) : m_image(nullptr)
{
	initialize_from_memory(dx_device, data, size, grayscale);
}

ImageLoader::~ImageLoader() {
    // m_image is preserved for texture life
}

void ImageLoader::initialize_from_memory(ID3D11Device* dx_device, const unsigned char* data, size_t size, bool grayscale)
{
	if (m_image != nullptr || !dx_device || !data || size == 0)
		return;

    int image_width = 0;
    int image_height = 0;
    int image_channels = 0;
    unsigned char* image_data_stb = stbi_load_from_memory(data, (int)size, &image_width, &image_height, &image_channels, 4);
    if (image_data_stb == nullptr) {
        return;
    }

    if (grayscale) {
        int total_pixels = image_width * image_height;
        for (int i = 0; i < total_pixels; ++i) {
            unsigned char* px = &image_data_stb[i * 4];
            unsigned char gray = (unsigned char)(0.299f * px[0] + 0.587f * px[1] + 0.114f * px[2]);
            px[0] = gray;
            px[1] = gray;
            px[2] = gray;
        }
    }

    D3D11_TEXTURE2D_DESC desc;
    ZeroMemory(&desc, sizeof(desc));
    desc.Width = image_width;
    desc.Height = image_height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;

    ID3D11Texture2D* pTexture = nullptr;
    D3D11_SUBRESOURCE_DATA subResource;
    subResource.pSysMem = image_data_stb;
    subResource.SysMemPitch = desc.Width * 4;
    subResource.SysMemSlicePitch = 0;
    
    HRESULT hr = dx_device->CreateTexture2D(&desc, &subResource, &pTexture);
    stbi_image_free(image_data_stb);
    if (FAILED(hr)) {
        return;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
    ZeroMemory(&srvDesc, sizeof(srvDesc));
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = desc.MipLevels;
    srvDesc.Texture2D.MostDetailedMip = 0;
    
    hr = dx_device->CreateShaderResourceView(pTexture, &srvDesc, &m_image);
    pTexture->Release();
}

void ImageLoader::initialize(ID3D11Device* dx_device, string_t image_url)
{
	if (m_image != nullptr)
		return;

	std::unique_ptr<std::remove_pointer_t<HINTERNET>, decltype(&InternetCloseHandle)>
		hInternet(InternetOpenA("ImGui ImageLoader", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0), InternetCloseHandle);

	if (!hInternet) {
		return;
	}

	std::unique_ptr<std::remove_pointer_t<HINTERNET>, decltype(&InternetCloseHandle)>
		hURL(InternetOpenUrlA(hInternet.get(), image_url.data(), NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE | INTERNET_FLAG_IGNORE_CERT_CN_INVALID | INTERNET_FLAG_IGNORE_CERT_DATE_INVALID, 0), InternetCloseHandle);

	if (!hURL) {
		return;
	}

	std::vector<BYTE> image_data;
	std::vector<BYTE> buffer(MAX_FILESIZE_TO_READ);
	DWORD bytes_read = 0;
	while (InternetReadFile(hURL.get(), buffer.data(), MAX_FILESIZE_TO_READ, &bytes_read) && bytes_read > 0) {
		image_data.insert(image_data.end(), buffer.data(), buffer.data() + bytes_read);
	}

    int image_width = 0;
    int image_height = 0;
    int image_channels = 0;
    unsigned char* image_data_stb = stbi_load_from_memory(image_data.data(), (int)image_data.size(), &image_width, &image_height, &image_channels, 4);
    if (image_data_stb == nullptr) {
        return;
    }

    D3D11_TEXTURE2D_DESC desc;
    ZeroMemory(&desc, sizeof(desc));
    desc.Width = image_width;
    desc.Height = image_height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;

    ID3D11Texture2D* pTexture = nullptr;
    D3D11_SUBRESOURCE_DATA subResource;
    subResource.pSysMem = image_data_stb;
    subResource.SysMemPitch = desc.Width * 4;
    subResource.SysMemSlicePitch = 0;
    
    HRESULT hr = dx_device->CreateTexture2D(&desc, &subResource, &pTexture);
    stbi_image_free(image_data_stb);
    if (FAILED(hr)) {
        return;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
    ZeroMemory(&srvDesc, sizeof(srvDesc));
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = desc.MipLevels;
    srvDesc.Texture2D.MostDetailedMip = 0;
    
    hr = dx_device->CreateShaderResourceView(pTexture, &srvDesc, &m_image);
    pTexture->Release();
}

ID3D11ShaderResourceView* ImageLoader::image() const noexcept
{
	return m_image;
}

#include "logo_image_bytes.h"

ID3D11ShaderResourceView* GetSunsetSilhouetteMask(ID3D11Device* dx_device)
{
	static ID3D11ShaderResourceView* s_mask = nullptr;
	if (s_mask != nullptr)
		return s_mask;
	if (!dx_device)
		return nullptr;

	int image_width = 0;
	int image_height = 0;
	int image_channels = 0;
	unsigned char* image_data_stb = stbi_load_from_memory(sunset_logo_image, (int)sunset_logo_image_size, &image_width, &image_height, &image_channels, 4);
	if (image_data_stb == nullptr) {
		return nullptr;
	}

	int total_pixels = image_width * image_height;
	for (int i = 0; i < total_pixels; i++) {
		unsigned char a = image_data_stb[i * 4 + 3];
		image_data_stb[i * 4 + 0] = 255;
		image_data_stb[i * 4 + 1] = 255;
		image_data_stb[i * 4 + 2] = 255;
		image_data_stb[i * 4 + 3] = a;
	}

	D3D11_TEXTURE2D_DESC desc;
	ZeroMemory(&desc, sizeof(desc));
	desc.Width = image_width;
	desc.Height = image_height;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = 0;

	ID3D11Texture2D* pTexture = nullptr;
	D3D11_SUBRESOURCE_DATA subResource;
	subResource.pSysMem = image_data_stb;
	subResource.SysMemPitch = desc.Width * 4;
	subResource.SysMemSlicePitch = 0;

	HRESULT hr = dx_device->CreateTexture2D(&desc, &subResource, &pTexture);
	stbi_image_free(image_data_stb);
	if (FAILED(hr)) {
		return nullptr;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
	ZeroMemory(&srvDesc, sizeof(srvDesc));
	srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = desc.MipLevels;
	srvDesc.Texture2D.MostDetailedMip = 0;

	hr = dx_device->CreateShaderResourceView(pTexture, &srvDesc, &s_mask);
	pTexture->Release();
	return s_mask;
}

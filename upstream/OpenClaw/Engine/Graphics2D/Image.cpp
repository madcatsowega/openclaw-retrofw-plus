#include <assert.h>
#include <SDL2/SDL_image.h>
#include "Image.h"
#include "../SharedDefines.h"

Image::Image()
    :
    m_pTexture(NULL),
    m_pMirroredTexture(NULL),
    m_Width(0),
    m_Height(0),
    m_OffsetX(0),
    m_OffsetY(0),
    m_CropRect{0, 0, 0, 0},
    m_bEmpty(false),
    m_bCropOpaque(false)
{
    
}

Image::Image(SDL_Texture* pSDLTexture)
    :
    m_pTexture(pSDLTexture),
    m_pMirroredTexture(NULL),
    m_OffsetX(0),
    m_OffsetY(0),
    m_bEmpty(false),
    m_bCropOpaque(false)
{
    assert(pSDLTexture != NULL);
    SDL_QueryTexture(pSDLTexture, NULL, NULL, &m_Width, &m_Height);
    m_CropRect = { 0, 0, m_Width, m_Height };
}

Image::~Image()
{
    if (m_pMirroredTexture) {
        SDL_DestroyTexture(m_pMirroredTexture);
        m_pMirroredTexture = NULL;
    }
    if (m_pTexture) {
        SDL_DestroyTexture(m_pTexture);
        m_pTexture = NULL;
    }
}

SDL_Texture* Image::GetMirroredTexture(SDL_Renderer* renderer)
{
    if (m_pMirroredTexture)
        return m_pMirroredTexture;
    if (!m_pTexture || !renderer || m_Width <= 0 || m_Height <= 0)
        return m_pTexture;

    Uint32 fmt = 0;
    int access = 0, w = 0, h = 0;
    if (SDL_QueryTexture(m_pTexture, &fmt, &access, &w, &h) != 0 || access != SDL_TEXTUREACCESS_STREAMING)
        return m_pTexture;

    void* srcPixels = NULL;
    int srcPitch = 0;
    if (SDL_LockTexture(m_pTexture, NULL, &srcPixels, &srcPitch) != 0)
        return m_pTexture;

    SDL_Texture* mirrored = SDL_CreateTexture(renderer, fmt, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!mirrored) {
        SDL_UnlockTexture(m_pTexture);
        return m_pTexture;
    }

    if (fmt == SDL_PIXELFORMAT_RGB565) {
        Uint16* tmp = new Uint16[(size_t)w * (size_t)h];
        for (int y = 0; y < h; ++y) {
            const Uint16* srcRow = (const Uint16*)((const Uint8*)srcPixels + (size_t)y * (size_t)srcPitch);
            Uint16* dstRow = tmp + (size_t)y * (size_t)w;
            for (int x = 0; x < w; ++x) {
                dstRow[x] = srcRow[w - 1 - x];
            }
        }
        SDL_UnlockTexture(m_pTexture);
        SDL_UpdateTexture(mirrored, NULL, tmp, w * (int)sizeof(Uint16));
        delete[] tmp;
    } else {
        Uint32* tmp = new Uint32[(size_t)w * (size_t)h];
        for (int y = 0; y < h; ++y) {
            const Uint32* srcRow = (const Uint32*)((const Uint8*)srcPixels + (size_t)y * (size_t)srcPitch);
            Uint32* dstRow = tmp + (size_t)y * (size_t)w;
            for (int x = 0; x < w; ++x) {
                dstRow[x] = srcRow[w - 1 - x];
            }
        }
        SDL_UnlockTexture(m_pTexture);
        SDL_UpdateTexture(mirrored, NULL, tmp, w * (int)sizeof(Uint32));
        delete[] tmp;
    }

    SDL_BlendMode bm = SDL_BLENDMODE_BLEND;
    SDL_GetTextureBlendMode(m_pTexture, &bm);
    SDL_SetTextureBlendMode(mirrored, bm);

    m_pMirroredTexture = mirrored;
    return m_pMirroredTexture;
}

SDL_Rect Image::GetPositonRect(int32_t x, int32_t y)
{
    int positionX = x - m_Width / 2 + m_OffsetX;
    int positionY = y - m_Height / 2 + m_OffsetY;

    SDL_Rect rect = { positionX, positionY, m_Width, m_Height };

    return rect;
}

static void PutPixel(SDL_Surface *surface, int x, int y, Uint32 pixel)
{
    int bpp = surface->format->BytesPerPixel;
    /* Here p is the address to the pixel we want to set */
    Uint8 *p = (Uint8 *)surface->pixels + y * surface->pitch + x * bpp;

    switch (bpp) {
    case 1:
        *p = pixel;
        break;

    case 2:
        *(Uint16 *)p = pixel;
        break;

    case 3:
        if (SDL_BYTEORDER == SDL_BIG_ENDIAN) {
            p[0] = (pixel >> 16) & 0xff;
            p[1] = (pixel >> 8) & 0xff;
            p[2] = pixel & 0xff;
        }
        else {
            p[0] = pixel & 0xff;
            p[1] = (pixel >> 8) & 0xff;
            p[2] = (pixel >> 16) & 0xff;
        }
        break;

    case 4:
        *(Uint32 *)p = pixel;
        break;
    }
}

SDL_Texture* Image::GetTextureFromPid(WapPid* pid, SDL_Renderer* renderer)
{
    assert(pid != NULL);
    assert(renderer != NULL);

    uint32_t width = pid->width;
    uint32_t height = pid->height;
    if (width == 0 || height == 0)
        return NULL;

#ifdef RETROFW
    uint32_t colorsCount = pid->colorsCount;
    uint32_t total = width * height;
    if (colorsCount > total) colorsCount = total;

    const WAP_ColorRGBA* c = pid->colors;
    bool hasAlpha = (colorsCount < total);
    if (!hasAlpha)
    {
        for (uint32_t i = 0; i < total; ++i)
        {
            if (c[i].a != 255) { hasAlpha = true; break; }
        }
    }

    Uint32 fmt = hasAlpha ? SDL_PIXELFORMAT_ARGB8888 : SDL_PIXELFORMAT_RGB565;
    SDL_Texture* texture = SDL_CreateTexture(renderer, fmt,
        SDL_TEXTUREACCESS_STREAMING, (int)width, (int)height);
    if (!texture)
        return NULL;

    void* dstPixels = NULL;
    int dstPitch = 0;
    if (SDL_LockTexture(texture, NULL, &dstPixels, &dstPitch) != 0)
    {
        SDL_DestroyTexture(texture);
        return NULL;
    }

    if (!hasAlpha)
    {
        for (uint32_t y = 0; y < height; ++y)
        {
            Uint16* row = (Uint16*)((Uint8*)dstPixels + (size_t)y * (size_t)dstPitch);
            uint32_t base = y * width;
            for (uint32_t x = 0; x < width; ++x)
            {
                const WAP_ColorRGBA& px = c[base + x];
                row[x] = (Uint16)(((px.r & 0xF8) << 8) | ((px.g & 0xFC) << 3) | (px.b >> 3));
            }
        }
    }
    else
    {
        for (uint32_t y = 0; y < height; ++y)
        {
            Uint32* row = (Uint32*)((Uint8*)dstPixels + (size_t)y * (size_t)dstPitch);
            uint32_t base = y * width;
            uint32_t rowEnd = (base + width <= colorsCount) ? width : (colorsCount > base ? colorsCount - base : 0);
            for (uint32_t x = 0; x < rowEnd; ++x)
            {
                const WAP_ColorRGBA& px = c[base + x];
                row[x] = ((Uint32)px.a << 24) | ((Uint32)px.r << 16) | ((Uint32)px.g << 8) | (Uint32)px.b;
            }
            for (uint32_t x = rowEnd; x < width; ++x)
                row[x] = 0;
        }
    }

    SDL_UnlockTexture(texture);
    SDL_SetTextureBlendMode(texture, hasAlpha ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
    return texture;
#else
    SDL_Surface* surface = Util::CreateRGBSurface(0, width, height, 32);
    assert(surface != NULL);

    uint32_t colorIdx;
    uint32_t colorsCount = pid->colorsCount;
    for (colorIdx = 0; colorIdx < colorsCount; colorIdx++)
    {
        WAP_ColorRGBA color = pid->colors[colorIdx];
        uint32_t x = colorIdx % width;
        uint32_t y = colorIdx / width;

        PutPixel(surface, x, y, SDL_MapRGBA(surface->format, color.r, color.g, color.b, color.a));
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    return texture;
#endif
}

Image* Image::CreateImage(WapPid* pid, SDL_Renderer* renderer)
{
    Image* image = new Image();
    if (!image->Initialize(pid, renderer))
    {
        delete image;
        return NULL;
    }

    return image;
}

Image* Image::CreatePcxImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer, bool useColorKey, SDL_Color colorKey)
{
    Image* pImage = new Image();
    SDL_RWops* pRWops = SDL_RWFromMem((void*)rawBuffer, size);
    SDL_Surface* pSurface = IMG_LoadPCX_RW(pRWops);
    if (pSurface == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (useColorKey)
    {
        SDL_SetColorKey(pSurface, SDL_TRUE, SDL_MapRGB(pSurface->format, colorKey.r, colorKey.g, colorKey.b));
    }

    SDL_Texture* pTexture = SDL_CreateTextureFromSurface(renderer, pSurface);
    SDL_FreeSurface(pSurface);

    if (pTexture == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (!pImage->Initialize(pTexture))
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        SDL_DestroyTexture(pTexture);
        return NULL;
    }

    return pImage;
}

Image* Image::CreatePngImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer)
{
    Image* pImage = new Image();
    SDL_RWops* pRWops = SDL_RWFromMem((void*)rawBuffer, size);
    SDL_Surface* pSurface = IMG_LoadPNG_RW(pRWops);
    if (pSurface == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    SDL_Texture* pTexture = SDL_CreateTextureFromSurface(renderer, pSurface);
    SDL_FreeSurface(pSurface);

    if (pTexture == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (!pImage->Initialize(pTexture))
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        SDL_DestroyTexture(pTexture);
        return NULL;
    }

    return pImage;
}

Image* Image::CreateImageFromColor(SDL_Color color, int w, int h, SDL_Renderer* pRenderer)
{
    Image* pImage = new Image();

    SDL_Surface* pSurface = SDL_CreateRGBSurface(0, w, h, 32, 0, 0, 0, 0);
    SDL_FillRect(pSurface, NULL, SDL_MapRGB(pSurface->format, color.r, color.g, color.b));
    SDL_Texture* pTextureRect = SDL_CreateTextureFromSurface(pRenderer, pSurface);

    SDL_FreeSurface(pSurface);

    if (pTextureRect == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (!pImage->Initialize(pTextureRect))
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        SDL_DestroyTexture(pTextureRect);
        return NULL;
    }

    return pImage;
}

bool Image::Initialize(WapPid* pid, SDL_Renderer* renderer)
{
    if (pid == NULL || renderer == NULL)
    {
        return false;
    }

    m_Width = pid->width;
    m_Height = pid->height;
    m_OffsetX = pid->offsetX;
    m_OffsetY = pid->offsetY;
    m_CropRect = { 0, 0, m_Width, m_Height };
    m_bEmpty = false;
    m_bCropOpaque = false;

#ifdef RETROFW
    if (m_Width > 0 && m_Height > 0)
    {
        uint32_t total = (uint32_t)m_Width * (uint32_t)m_Height;
        uint32_t count = pid->colorsCount < total ? pid->colorsCount : total;
        const WAP_ColorRGBA* c = pid->colors;
        int minX = m_Width, minY = m_Height, maxX = -1, maxY = -1;
        for (uint32_t y = 0; y < (uint32_t)m_Height; ++y)
        {
            uint32_t base = y * (uint32_t)m_Width;
            if (base >= count) break;
            uint32_t rowEnd = (base + (uint32_t)m_Width <= count) ? (uint32_t)m_Width : (count - base);
            for (uint32_t x = 0; x < rowEnd; ++x)
            {
                if (c[base + x].a != 0)
                {
                    if ((int)x < minX) minX = (int)x;
                    if ((int)x > maxX) maxX = (int)x;
                    if ((int)y < minY) minY = (int)y;
                    if ((int)y > maxY) maxY = (int)y;
                }
            }
        }
        if (maxX < minX)
        {
            m_bEmpty = true;
            m_CropRect = { 0, 0, 0, 0 };
            SDL_Texture* dummy = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                SDL_TEXTUREACCESS_STATIC, 1, 1);
            if (dummy)
            {
                Uint32 zero = 0;
                SDL_UpdateTexture(dummy, NULL, &zero, 4);
                SDL_SetTextureBlendMode(dummy, SDL_BLENDMODE_BLEND);
            }
            m_pTexture = dummy;
            return (m_pTexture != NULL);
        }
        m_CropRect = { minX, minY, maxX - minX + 1, maxY - minY + 1 };
        bool cropOpaque = true;
        for (int y = minY; y <= maxY && cropOpaque; ++y)
        {
            uint32_t base = (uint32_t)y * (uint32_t)m_Width;
            for (int x = minX; x <= maxX; ++x)
            {
                uint32_t idx = base + (uint32_t)x;
                if (idx >= count || c[idx].a != 255) { cropOpaque = false; break; }
            }
        }
        m_bCropOpaque = cropOpaque;
    }
#endif

    m_pTexture = GetTextureFromPid(pid, renderer);
    if (m_pTexture == NULL)
    {
        return false;
    }

    return true;
}

bool Image::Initialize(SDL_Texture* pTexture)
{
    if (pTexture == NULL)
    {
        return false;
    }

    SDL_QueryTexture(pTexture, NULL, NULL, &m_Width, &m_Height);
    m_OffsetX = m_OffsetY = 0;
    m_CropRect = { 0, 0, m_Width, m_Height };
    m_bEmpty = false;
    m_bCropOpaque = false;
    m_pTexture = pTexture;

    return true;
}
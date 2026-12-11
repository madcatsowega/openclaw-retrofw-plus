#ifndef IMAGE_H_
#define IMAGE_H_

#include <libwap.h>
#include <SDL2/SDL.h>
#include <stdint.h>

class Image
{
public:
    Image();
    Image(SDL_Texture* pSDLTexture);
    ~Image();

    static SDL_Texture* GetTextureFromPid(WapPid* pid, SDL_Renderer* renderer);
    static Image* CreateImage(WapPid* pid, SDL_Renderer* renderer);
    static Image* CreatePcxImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer, bool useColorKey = false, SDL_Color colorKey = { 0, 0, 0, 0 });
    static Image* CreatePngImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer);
    static Image* CreateImageFromColor(SDL_Color color, int w, int h, SDL_Renderer* pRenderer);

    inline SDL_Texture* GetTexture() { return m_pTexture; }
    SDL_Texture* GetMirroredTexture(SDL_Renderer* renderer);
    inline int GetWidth() { return m_Width; }
    inline int GetHeight() { return m_Height; }
    inline int GetOffsetX() { return m_OffsetX; }
    inline int GetOffsetY() { return m_OffsetY; }
    inline bool IsEmpty() const { return m_bEmpty; }
    inline bool IsCropOpaque() const { return m_bCropOpaque; }
    inline const SDL_Rect& GetCropRect() const { return m_CropRect; }

    void SetOffset(int x, int y) { m_OffsetX = x; m_OffsetY = y; }

    SDL_Rect GetPositonRect(int32_t x, int32_t y);

private:
    bool Initialize(WapPid* pid, SDL_Renderer* renderer);
    bool Initialize(SDL_Texture* pTexture);

    SDL_Texture* m_pTexture;
    SDL_Texture* m_pMirroredTexture;
    int m_Width;
    int m_Height;
    int m_OffsetX;
    int m_OffsetY;
    SDL_Rect m_CropRect;
    bool m_bEmpty;
    bool m_bCropOpaque;
};

#endif

#pragma once

struct SDL_Renderer;
struct SDL_Texture;
struct SDL_FPoint;
#include "core/Frame.h"

#include <cstdint>

namespace Framenote {

// CanvasRenderer owns the SDL textures for the canvas, onion skins, preview,
// and checkerboard. It is created per-tab and lives in DocumentTab.
//
// Pixel format: SDL_PIXELFORMAT_ARGB8888, SDL_SCALEMODE_NEAREST.
// uploadFrame() crops the visible canvas region from the frame buffer
// so that buffer-larger-than-canvas is handled correctly. The raw upload
// functions take a BGRA buffer of exactly canvasW * canvasH * 4 bytes, such as
// the output of Document::composite().
class CanvasRenderer {
public:
    CanvasRenderer(SDL_Renderer* renderer, int canvasW, int canvasH);
    ~CanvasRenderer();

    // Non-copyable — owns GPU textures
    CanvasRenderer(const CanvasRenderer&) = delete;
    CanvasRenderer& operator=(const CanvasRenderer&) = delete;

    // Resize canvas (destroys and recreates textures + checkerboard)
    void resize(int newW, int newH);

    // Upload pixel data from frame into the canvas texture.
    // Handles the case where frame.bufferWidth() > canvasW by cropping.
    void uploadFrame(const Frame& frame);
    void uploadComposite(const uint8_t* bgra);

    // Upload a neighbouring frame for onion skin ghost rendering.
    void uploadOnionFrame(const Frame& frame, float opacity);
    void uploadOnion(const uint8_t* bgra, bool next, float opacity);

    // Upload the frame shown by the Preview panel.
    void uploadPreview(const uint8_t* bgra);

    SDL_Texture* canvasTexture()    const { return m_canvasTex; }
    SDL_Texture* onionTexture()     const { return m_onionTex; }
    SDL_Texture* onionNextTexture() const { return m_onionNextTex; }
    SDL_Texture* previewTexture()   const { return m_previewTex; }

    // Rebuild the checkerboard texture at the current canvas size.
    // Called automatically on construction and resize.
    void buildCheckerboard(float squareSize);
    SDL_Texture* checkerboardTexture() const { return m_checkerTex; }

    // Convert screen coordinates to canvas pixel coordinates.
    // Returns false if the point is outside the canvas.
    bool screenToCanvas(float sx, float sy,
                        SDL_FPoint canvasPos, SDL_FPoint canvasSize,
                        int& outX, int& outY) const;

    int canvasW() const { return m_canvasW; }
    int canvasH() const { return m_canvasH; }

private:
    void createTextures();
    void destroyTextures();
    SDL_Texture* createStreamingTexture();
    void uploadCropped(SDL_Texture* texture, const Frame& frame);

    SDL_Renderer* m_renderer     = nullptr;
    SDL_Texture*  m_canvasTex    = nullptr;
    SDL_Texture*  m_onionTex     = nullptr;
    SDL_Texture*  m_onionNextTex = nullptr;
    SDL_Texture*  m_previewTex   = nullptr;
    SDL_Texture*  m_checkerTex   = nullptr; // pre-rendered transparency grid
    int           m_canvasW      = 0;
    int           m_canvasH      = 0;
};

} // namespace Framenote

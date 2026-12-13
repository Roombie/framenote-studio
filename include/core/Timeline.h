#pragma once

#include <functional>

#include "core/Document.h"

namespace Framenote {

// Manages animation playback state.
// Completely decoupled from SDL — call tick() with delta time each frame.
//
// Per-frame holds come from an optional callback so the timeline never has a
// stale copy of the document's hold list. Without a callback every frame lasts
// one tick (1/fps).
class Timeline {
public:
    Timeline() = default;

    // ── Playback control ──────────────────────────────────────────────────────
    void play();
    void pause();
    void stop();   // pause + rewind to frame 0
    bool isPlaying() const { return m_playing; }

    // ── Frame navigation ──────────────────────────────────────────────────────
    int  currentFrame()  const { return m_currentFrame; }
    void setCurrentFrame(int index);
    void nextFrame();
    void prevFrame();

    // ── Settings ──────────────────────────────────────────────────────────────
    int  fps()         const { return m_fps; }
    void setFps(int fps)     { m_fps = fps < 1 ? 1 : (fps > 60 ? 60 : fps); }

    int  frameCount()  const { return m_frameCount; }
    void setFrameCount(int count);

    PlaybackMode playbackMode() const { return m_mode; }
    void setPlaybackMode(PlaybackMode mode) { m_mode = mode; m_direction = 1; }

    // Backward-compatible loop toggle (Loop <-> Once).
    bool looping()     const { return m_mode != PlaybackMode::Once; }
    void setLooping(bool loop) { setPlaybackMode(loop ? PlaybackMode::Loop : PlaybackMode::Once); }

    // Frame holds (display duration in ticks of 1/fps).
    std::function<int(int frameIndex)> frameHoldProvider;
    int frameHold(int index) const;

    // Loop range (inclusive). -1/-1 plays the whole animation.
    bool hasLoopRange() const { return m_loopStart >= 0 && m_loopEnd >= 0; }
    int  loopStart() const { return m_loopStart; }
    int  loopEnd()   const { return m_loopEnd; }
    void setLoopRange(int start, int end);
    void clearLoopRange();
    int  playStart() const; // effective first frame during playback
    int  playEnd()   const; // effective last frame during playback

    // ── Onion skinning ────────────────────────────────────────────────────────
    bool onionSkinEnabled()    const { return m_onionSkin; }
    void setOnionSkin(bool on)       { m_onionSkin = on; }
    bool onionSkinNextEnabled() const { return m_onionNext; }
    void setOnionSkinNext(bool on)    { m_onionNext = on; }
    float onionSkinOpacity()   const { return m_onionOpacity; }
    void  setOnionSkinOpacity(float v) { m_onionOpacity = v < 0.05f ? 0.05f : (v > 1.f ? 1.f : v); }

    // ── Tick: call every render loop with deltaTime in seconds ────────────────
    // Returns true if the current frame changed (so renderer knows to redraw)
    bool tick(float deltaTime);

    // ── Callback: fired when frame changes ────────────────────────────────────
    std::function<void(int frameIndex)> onFrameChanged;

private:
    bool advance(); // one step in the current direction; false when Once finishes

    int    m_currentFrame  = 0;
    int    m_frameCount    = 1;
    int    m_fps           = 8;
    bool   m_playing       = false;
    PlaybackMode m_mode    = PlaybackMode::Loop;
    int    m_direction     = 1;
    int    m_loopStart     = -1;
    int    m_loopEnd       = -1;
    bool   m_onionSkin     = true;
    bool   m_onionNext     = false;
    float  m_onionOpacity  = 0.4f;
    double m_accumulator   = 0.0; // accumulated time since last frame advance
};

} // namespace Framenote

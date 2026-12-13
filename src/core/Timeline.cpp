#include "core/Timeline.h"
#include <algorithm>
#include <cmath>

namespace Framenote {

void Timeline::play() {
    m_playing = true;
    m_accumulator = 0.0;
    m_direction = 1;
    // Start inside the loop range so a range feels like a sub-animation.
    if (hasLoopRange() && (m_currentFrame < playStart() || m_currentFrame > playEnd()))
        setCurrentFrame(playStart());
    else if (m_mode == PlaybackMode::Once && m_currentFrame >= playEnd())
        setCurrentFrame(playStart());
}

void Timeline::pause() {
    m_playing    = false;
    m_accumulator = 0.0;
}

void Timeline::stop() {
    pause();
    setCurrentFrame(0);
}

void Timeline::setCurrentFrame(int index) {
    int clamped = std::clamp(index, 0, m_frameCount - 1);
    if (clamped != m_currentFrame) {
        m_currentFrame = clamped;
        if (onFrameChanged) onFrameChanged(m_currentFrame);
    }
}

void Timeline::nextFrame() {
    int next = m_currentFrame + 1;
    if (next >= m_frameCount) next = looping() ? 0 : m_frameCount - 1;
    setCurrentFrame(next);
}

void Timeline::prevFrame() {
    int prev = m_currentFrame - 1;
    if (prev < 0) prev = looping() ? m_frameCount - 1 : 0;
    setCurrentFrame(prev);
}

void Timeline::setFrameCount(int count) {
    m_frameCount = std::max(1, count);
    if (m_currentFrame >= m_frameCount)
        setCurrentFrame(m_frameCount - 1);
    if (hasLoopRange()) {
        m_loopStart = std::clamp(m_loopStart, 0, m_frameCount - 1);
        m_loopEnd = std::clamp(m_loopEnd, 0, m_frameCount - 1);
        if (m_loopStart > m_loopEnd) std::swap(m_loopStart, m_loopEnd);
    }
}

int Timeline::frameHold(int index) const {
    if (!frameHoldProvider || index < 0 || index >= m_frameCount) return 1;
    return std::clamp(frameHoldProvider(index), 1, Document::MAX_HOLD);
}

void Timeline::setLoopRange(int start, int end) {
    if (start < 0 || end < 0) { clearLoopRange(); return; }
    if (start > end) std::swap(start, end);
    m_loopStart = std::clamp(start, 0, m_frameCount - 1);
    m_loopEnd = std::clamp(end, 0, m_frameCount - 1);
}

void Timeline::clearLoopRange() {
    m_loopStart = -1;
    m_loopEnd = -1;
}

int Timeline::playStart() const {
    return hasLoopRange() ? std::clamp(m_loopStart, 0, m_frameCount - 1) : 0;
}

int Timeline::playEnd() const {
    return hasLoopRange() ? std::clamp(m_loopEnd, 0, m_frameCount - 1) : m_frameCount - 1;
}

bool Timeline::advance() {
    const int start = playStart();
    const int end = playEnd();
    if (start >= end) {
        // A single-frame range cannot advance.
        return m_mode != PlaybackMode::Once;
    }
    if (m_currentFrame < start || m_currentFrame > end) {
        setCurrentFrame(start);
        return true;
    }
    switch (m_mode) {
    case PlaybackMode::Once:
        if (m_currentFrame >= end) return false;
        setCurrentFrame(m_currentFrame + 1);
        return true;
    case PlaybackMode::Loop:
        setCurrentFrame(m_currentFrame >= end ? start : m_currentFrame + 1);
        return true;
    case PlaybackMode::PingPong:
        if (m_direction > 0 && m_currentFrame >= end) m_direction = -1;
        else if (m_direction < 0 && m_currentFrame <= start) m_direction = 1;
        setCurrentFrame(m_currentFrame + m_direction);
        return true;
    }
    return false;
}

bool Timeline::tick(float deltaTime) {
    if (!m_playing || m_frameCount <= 1) return false;
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return false;

    const double tickDuration = 1.0 / static_cast<double>(m_fps);
    m_accumulator += static_cast<double>(deltaTime);

    const int previous = m_currentFrame;
    // Bounded: delta time is clamped by callers, and each step consumes >= 1/60 s.
    for (int guard = 0; guard < 100000; ++guard) {
        const double frameDuration = tickDuration * frameHold(m_currentFrame);
        // Tolerance avoids losing an exact frame boundary to float input rounding.
        if (m_accumulator + frameDuration * 1e-6 < frameDuration) break;
        m_accumulator -= frameDuration;
        if (!advance()) {
            pause();
            break;
        }
    }
    if (m_accumulator < 0.0) m_accumulator = 0.0;
    return m_currentFrame != previous;
}

} // namespace Framenote

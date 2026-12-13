#include "core/DocumentTab.h"
#include "core/Selection.h"

namespace Framenote {

void DocumentTab::syncTimelineWithDocument() {
    if (!document || !timeline)
        return;

    Document* doc = document.get();
    timeline->frameHoldProvider = [doc](int index) {
        return index >= 0 && index < doc->frameCount() ? doc->frameHold(index) : 1;
    };
    timeline->setFrameCount(doc->frameCount());
    timeline->setFps(doc->fps());
    if (timeline->playbackMode() != doc->playbackMode())
        timeline->setPlaybackMode(doc->playbackMode());
    if (doc->hasLoopRange())
        timeline->setLoopRange(doc->loopStart(), doc->loopEnd());
    else
        timeline->clearLoopRange();

    syncPreviewTimeline();
}

void DocumentTab::syncPreviewTimeline() {
    if (!document || !timeline)
        return;

    if (!previewTimeline)
        previewTimeline = std::make_unique<Timeline>();

    previewTimeline->frameHoldProvider = timeline->frameHoldProvider;
    previewTimeline->setFrameCount(document->frameCount());
    previewTimeline->setFps(timeline->fps());
    if (previewTimeline->playbackMode() != timeline->playbackMode())
        previewTimeline->setPlaybackMode(timeline->playbackMode());
    if (timeline->hasLoopRange())
        previewTimeline->setLoopRange(timeline->loopStart(), timeline->loopEnd());
    else
        previewTimeline->clearLoopRange();
}

std::unique_ptr<DocumentTab> DocumentTab::createBlank(
    SDL_Renderer* sdlRenderer,
    const std::string& name,
    int w, int h, int fps)
{
    auto tab = std::make_unique<DocumentTab>();
    tab->name     = name;
    tab->document = std::make_unique<Document>(w, h);
    tab->document->setFps(fps);
    tab->document->addFrame();
    tab->document->clearDirty();
    tab->timeline = std::make_unique<Timeline>();
    tab->history   = std::make_unique<History>();
    tab->renderer  = std::make_unique<CanvasRenderer>(sdlRenderer, w, h);
    tab->selection = std::make_unique<Selection>(w, h);
    tab->syncTimelineWithDocument();
    return tab;
}

} // namespace Framenote

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Rendering/PageLayout.h"

#include <atomic>
#include <memory>

namespace monster
{
    // Lays out Scribe text (a monster's item( ... ) block) alone on one
    // white page, as wide as a Scribe page's text and as tall as the
    // statblock. May run on any thread (see textEngineMutex()); nullptr if
    // `cancel` is set first.
    std::shared_ptr<scribe::PageLayout> layoutStatblock(const QString &scribeText,
                                                        scribe::Theme theme,
                                                        const std::atomic<bool> *cancel = nullptr);
    // The same on A4 pages with a Scribe page's margins, the statblock at
    // the top of the first (and continuing on the next if it is that long).
    std::shared_ptr<scribe::PageLayout> layoutStatblockOnA4(const QString &scribeText,
                                                            scribe::Theme theme);
    // Writing the pages (PDF, image): scribe::writePdf and
    // scribe::renderPage in Rendering/PageOutput.h, shared with pf2scribe.
} // namespace monster

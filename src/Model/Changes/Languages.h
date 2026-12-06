// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Languages: "languages", "languagesAlways", "languageExtras" and "removeLanguages"
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Languages
    {
        // Added if missing: languages (only to a creature that has some).
        QStringList languages;
        // Languages added even to a creature with none (ancestries).
        bool languagesAlways = false;
        // After the languages' semicolon, added if missing or raised to
        // this amount ("telepathy 100 feet"), even to a creature without
        // languages.
        QStringList languageExtras;
        // Languages it loses, before this one's own are added: "all" (every
        // one, and everything after the semicolon: telepathy too) or names
        // ("Common"; "telepathy" takes "telepathy 100 feet").
        QStringList removeLanguages;
    };

    // Reads its keys from a "changes" object.
    void read(Languages &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyLanguages(const Languages &part, Context &c);
} // namespace monster::changes

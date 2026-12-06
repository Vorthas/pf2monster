// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Changes/Common.h"

// Speeds: "speeds", "landSpeed", "derivedSpeeds" and "landToFly"
// (see Model/Changes/Common.h for the parts).
namespace monster::changes
{
    struct Speeds
    {
        // A Speed worked out from its other Speeds (Amphibious: swim Speed
        // half its land Speed).
        struct DerivedSpeed
        {
            QString type;        // "swim", or "land"
            QString from;        // "land", "swim", ... or "fastest"
            bool half = false;   // rounded down to a multiple of 5
            int min = 5;
            bool onlyIfMissing = true; // else raised to it if smaller
            QString when;              // only when this choice is made
        };
        // Added, or raised to this amount if it has a smaller one.
        std::vector<Typed> speeds;
        std::vector<DerivedSpeed> derivedSpeeds;
        // The land Speed: set to `landSet`, raised by `landAdd`, lowered to
        // `landMax` ("20 feet if higher"), raised to `landMin` ("30 feet if
        // lower"; Nosferatu: "5 feet or to 30 feet, whichever is higher").
        std::optional<int> landSet;
        std::optional<int> landAdd;
        std::optional<int> landMax;
        std::optional<int> landMin;
        // Its land Speed becomes a fly Speed (Ghost: "fly 25 feet").
        bool landToFly = false;
    };

    // Reads its keys from a "changes" object.
    void read(Speeds &part, const QJsonObject &changes);

    // Its steps, in the order apply() calls them (Model/Adjustments.cpp).
    void applyDerivedSpeeds(const Speeds &part, Context &c);
    void applyLandSpeed(const Speeds &part, Context &c);
    void applySpeeds(const Speeds &part, Context &c);
} // namespace monster::changes

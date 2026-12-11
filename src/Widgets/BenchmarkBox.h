// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#pragma once

#include "Model/Benchmarks.h"

#include <QComboBox>

// The benchmark box of a statistic (High, Moderate, Low, ...), listing one
// table's benchmarks. A benchmark from a file that the table doesn't have
// (an "extreme" Hit Points the tables have no column for) is kept and listed
// as written, and the box shows it as an error: outlined in red, with a
// tooltip, until a benchmark the table has is chosen.
class BenchmarkBox : public QComboBox
{
    Q_OBJECT

public:
    explicit BenchmarkBox(monster::Table table, QWidget *parent = nullptr);

    // Shows `benchmark` (any case), adding it at the end of the list if the
    // table doesn't have it. Drops an unknown one added before.
    void select(const QString &benchmark);

    // The benchmark shown isn't one of the table's.
    bool unknown() const { return unknown_; }

    // `benchmark` is one of `table`'s (any case).
    static bool known(monster::Table table, const QString &benchmark);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    bool unknown_ = false;
};

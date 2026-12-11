// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

#include "Widgets/BenchmarkBox.h"

#include <QPainter>
#include <QPen>

namespace
{
    // Marks the item added for a benchmark the table doesn't have.
    constexpr int kUnknownRole = Qt::UserRole + 1;

    // A red that reads on light and dark themes.
    const QColor kErrorColor(0xd0, 0x30, 0x30);
}

BenchmarkBox::BenchmarkBox(monster::Table table, QWidget *parent)
    : QComboBox(parent)
{
    for (const QString &name : monster::benchmarks(table))
    {
        QString label = name;
        label[0] = label[0].toUpper();
        addItem(label, name);
    }
}

bool BenchmarkBox::known(monster::Table table, const QString &benchmark)
{
    return monster::benchmarks(table).contains(benchmark.trimmed(), Qt::CaseInsensitive);
}

void BenchmarkBox::select(const QString &benchmark)
{
    for (int i = count() - 1; i >= 0; --i)
    {
        if (itemData(i, kUnknownRole).toBool())
        {
            removeItem(i);
        }
    }
    int index = findData(benchmark.trimmed().toLower(), Qt::UserRole, Qt::MatchFixedString);
    unknown_ = index < 0;
    if (unknown_)
    {
        addItem(benchmark.isEmpty() ? tr("(none)") : benchmark, benchmark);
        index = count() - 1;
        setItemData(index, true, kUnknownRole);
        setItemData(index, kErrorColor, Qt::ForegroundRole);
    }
    setCurrentIndex(index);
    setToolTip(unknown_ ? tr("\"%1\" isn't a benchmark for this statistic: the file has an "
                             "erroneous value. Choose one from the list.")
                              .arg(benchmark)
                        : QString());
    update();
}

void BenchmarkBox::paintEvent(QPaintEvent *event)
{
    QComboBox::paintEvent(event);
    if (!unknown_)
    {
        return;
    }
    // Drawn over the style's box, so it looks the same with any style.
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QPen pen(kErrorColor);
    pen.setWidth(2);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 3, 3);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vorthas

// PageLayout::images() and missingImages(): the images a document refers
// to, by the name used in the markdown, split into those loaded and those
// drawn as a placeholder; each name once, however often it's used.

#include "RenderTestHelpers.h"

#include <QApplication>
#include <QTemporaryDir>

class ImageListTests : public QObject
{
    Q_OBJECT

    private slots:
    void foundAndMissing();
    void noImages();
};

void ImageListTests::foundAndMissing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage picture(40, 30, QImage::Format_RGB32);
    picture.fill(Qt::darkRed);
    QVERIFY(picture.save(dir.filePath(QStringLiteral("found.png"))));

    const QString markdown = QStringLiteral(
        "![One](found.png)\n\nText between.\n\n![Gone](missing.png)\n\n"
        "![Again](found.png)\n\n![Gone again](missing.png)\n");
    const auto layout = scribe::PageLayout::build(scribe::parse(markdown), scribe::PageSpec{},
                                                  scribe::Theme::pathfinder(), dir.path());
    QVERIFY(layout);
    QCOMPARE(layout->images(), QStringList{QStringLiteral("found.png")});
    QCOMPARE(layout->missingImages(), QStringList{QStringLiteral("missing.png")});
}

void ImageListTests::noImages()
{
    const auto layout = rendertest::layout(QStringLiteral("Just text."));
    QVERIFY(layout->images().isEmpty());
    QVERIFY(layout->missingImages().isEmpty());
}

RENDER_TEST_MAIN(ImageListTests)
#include "ImageListTests.moc"

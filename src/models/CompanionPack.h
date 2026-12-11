#pragma once

#include <QHash>
#include <QList>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QStringList>

// One animation of a companion: atlas frame numbers played at fps.
struct CompanionAnimation {
    QList<int> frames;
    int fps = 8;
    bool loop = true;
};

// A character for the companion system, read from a folder with:
//   atlas.png      frames in same-size cells, feet on a common baseline
//   frames.json    cell size, cells per row, anchor (made by tools/spritecut)
//   companion.json name, price, animations
// Only the description is read here; the atlas image is loaded by the
// widget that shows the companion, and only for the equipped one.
struct CompanionPack {
    QString id;            // folder name, e.g. "guts"; shop item is "companion.<id>"
    QString name;
    QString description;
    QString special;       // what its special animation shows
    int price = 1000;
    bool facesRight = true;   // direction of the walking frames
    QString dir;
    QSize cell;
    int perRow = 0;
    int frameCount = 0;
    QPoint anchor;         // feet position inside a cell
    QHash<QString, CompanionAnimation> animations;
    QStringList problems;  // frames that don't exist, missing basics...

    bool isValid() const { return !cell.isEmpty() && perRow > 0 && animations.contains("idle"); }
    QString atlasPath() const { return dir + "/atlas.png"; }
    QString shopId() const { return "companion." + id; }

    // The animation to play for a wanted one, following fallbacks when a
    // character doesn't have it (e.g. "run" -> "walk", "special" -> "celebrate").
    QString resolve(const QString& wanted) const;

    static CompanionPack load(const QString& dir);
    // Folders searched: "companions" next to Focal.exe, then AppData\Focal\companions.
    static QStringList searchPaths();
    // Every valid pack found (first one wins when an id appears twice).
    static const QList<CompanionPack>& installed();
    static const CompanionPack* find(const QString& shopOrPackId);
};

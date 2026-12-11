#include "models/CompanionPack.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace {

QJsonObject readJson(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

} // namespace

QString CompanionPack::resolve(const QString& wanted) const
{
    static const QHash<QString, QStringList> fallbacks = {
        {"run", {"walk"}},
        {"celebrate", {"happy", "jump"}},
        {"happy", {"celebrate"}},
        {"click", {"surprised", "happy"}},
        {"surprised", {"click", "happy"}},
        {"special", {"celebrate", "happy"}},
        {"study", {"sit"}},
        {"sleep", {"sit"}},
        {"jump", {"happy"}},
    };
    if (animations.contains(wanted))
        return wanted;
    for (const QString& alt : fallbacks.value(wanted))
        if (animations.contains(alt))
            return alt;
    return "idle";
}

CompanionPack CompanionPack::load(const QString& dir)
{
    CompanionPack p;
    p.dir = dir;
    p.id = QFileInfo(dir).fileName();
    const QJsonObject frames = readJson(dir + "/frames.json");
    const QJsonObject meta = readJson(dir + "/companion.json");
    if (frames.isEmpty() || meta.isEmpty() || !QFile::exists(p.atlasPath())) {
        p.problems << "missing atlas.png, frames.json or companion.json";
        return p;
    }
    const QJsonArray cell = frames["cell"].toArray();
    const QJsonArray anchor = frames["anchor"].toArray();
    p.cell = QSize(cell.at(0).toInt(), cell.at(1).toInt());
    p.perRow = frames["perRow"].toInt();
    p.frameCount = int(frames["frames"].toArray().size());
    // Trust the image, not just the JSON: frames outside the real atlas grid
    // would draw blank or clipped (reads the size only, no decoding).
    const QSize atlasSize = QImageReader(p.atlasPath()).size();
    if (p.cell.isEmpty() || !atlasSize.isValid()) {
        p.problems << "unreadable atlas or empty cell size";
        p.perRow = 0;
        return p;
    }
    const int cols = atlasSize.width() / p.cell.width(), rows = atlasSize.height() / p.cell.height();
    if (p.perRow > cols)
        p.perRow = cols;
    if (p.frameCount > p.perRow * rows) {
        p.problems << QString("frames.json lists %1 frames, the atlas holds %2").arg(p.frameCount).arg(p.perRow * rows);
        p.frameCount = p.perRow * rows;
    }
    p.anchor = QPoint(anchor.at(0).toInt(p.cell.width() / 2), anchor.at(1).toInt(p.cell.height()));

    p.name = meta["name"].toString(p.id);
    p.description = meta["description"].toString();
    p.special = meta["special"].toString();
    p.price = qMax(0, meta["price"].toInt(1000));   // prices are set per character
    p.facesRight = meta["facing"].toString("right") != "left";
    const QJsonObject anims = meta["animations"].toObject();
    for (auto it = anims.begin(); it != anims.end(); ++it) {
        const QJsonObject a = it.value().toObject();
        CompanionAnimation anim;
        anim.fps = qBound(1, a["fps"].toInt(8), 30);
        anim.loop = a["loop"].toBool(false);
        // A single frame may be written as a number instead of a list.
        const QJsonArray list = a["frames"].isArray() ? a["frames"].toArray() : QJsonArray{a["frames"]};
        for (const QJsonValue& v : list) {
            const int f = v.toInt(-1);
            if (f >= 0 && f < p.frameCount)
                anim.frames << f;
            else
                p.problems << QString("%1: frame %2 does not exist").arg(it.key()).arg(v.toInt(-1));
        }
        if (!anim.frames.isEmpty())
            p.animations.insert(it.key(), anim);
    }
    for (const char* basic : {"idle", "walk", "sleep", "study", "celebrate", "click", "special"})
        if (p.resolve(basic) == "idle" && QString(basic) != "idle")
            p.problems << QString("no animation for \"%1\" (uses idle)").arg(basic);
    if (!p.animations.contains("idle"))
        p.problems << "no idle animation";
    return p;
}

QStringList CompanionPack::searchPaths()
{
    return {QCoreApplication::applicationDirPath() + "/companions",
            QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/companions"};
}

const QList<CompanionPack>& CompanionPack::installed()
{
    static const QList<CompanionPack> packs = [] {
        QList<CompanionPack> found;
        QStringList seen;
        for (const QString& root : searchPaths()) {
            const QStringList dirs = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
            for (const QString& d : dirs) {
                if (seen.contains(d))
                    continue;
                CompanionPack p = load(root + "/" + d);
                if (p.isValid()) {
                    seen << d;
                    found << p;
                }
            }
        }
        return found;
    }();
    return packs;
}

const CompanionPack* CompanionPack::find(const QString& shopOrPackId)
{
    const QString id = shopOrPackId.startsWith("companion.") ? shopOrPackId.mid(10) : shopOrPackId;
    for (const CompanionPack& p : installed())
        if (p.id == id)
            return &p;
    return nullptr;
}

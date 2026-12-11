// spritecut: turns a raw character sprite sheet into a clean, normalized atlas.
//
//   spritecut <sheet.png> <outDir> [--cut N]
//
// 1. Background haze: the border alpha level is measured, everything at or
//    below it becomes transparent, the rest of the alpha range is stretched.
// 2. Frames are connected blobs of solid pixels. Small blobs (an "!", "zZz",
//    sparks) join the nearest big blob; blobs much wider than a typical frame
//    (two touching frames) are split at their thinnest column. Faint edge
//    pixels belong to the frame they touch; faint pixels touching nothing
//    (left-over haze) are dropped.
// 3. Frames are ordered like the sheet (rows top to bottom, left to right) and
//    put in same-size cells anchored at the feet, so the character never
//    changes size or jumps between frames.
// Writes atlas.png, frames.json and contact.png (atlas with frame numbers).
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QRect>
#include <algorithm>
#include <climits>
#include <cstdio>
#include <vector>

namespace {

int percentile(QList<int> v, double p)
{
    if (v.isEmpty())
        return 0;
    std::sort(v.begin(), v.end());
    return v[qBound(0, int(p * (v.size() - 1)), int(v.size() - 1))];
}

struct Blob {
    QRect box;
    int area = 0;
};

struct Frame {
    QRect box;       // grows as pieces join
    int area = 0;
    int row = 0;
    int anchorX = 0;
};

int rectGap(const QRect& a, const QRect& b)
{
    const int dx = qMax(0, qMax(a.left() - b.right(), b.left() - a.right()));
    const int dy = qMax(0, qMax(a.top() - b.bottom(), b.top() - a.bottom()));
    return qMax(dx, dy);
}

} // namespace

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 3) {
        std::fprintf(stderr, "usage: spritecut <sheet.png> <outDir> [--cut N]\n");
        return 2;
    }
    QImage sheet(args[1]);
    if (sheet.isNull()) {
        std::fprintf(stderr, "cannot read %s\n", qPrintable(args[1]));
        return 1;
    }
    sheet = sheet.convertToFormat(QImage::Format_ARGB32);
    const int W = sheet.width(), H = sheet.height();

    // ---- 0. Fake transparency: almost nothing is fully clear ---------------------------
    // Then the alpha channel is useless; key out the light background by color
    // instead, flooding from the edges through light, grey pixels only. Dark
    // outlines stop the flood, so whites inside the character survive.
    long clear = 0;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            clear += qAlpha(sheet.pixel(x, y)) == 0;
    const bool colorKey = args.contains("--key") || clear < long(W) * H / 20;
    if (colorKey) {
        auto isBackground = [&](int x, int y) {
            const QRgb c = sheet.pixel(x, y);
            const int hi = qMax(qRed(c), qMax(qGreen(c), qBlue(c))), lo = qMin(qRed(c), qMin(qGreen(c), qBlue(c)));
            return lo > 205 && hi - lo < 22;
        };
        std::vector<char> bg(size_t(W) * H, 0);
        std::vector<int> todo;
        for (int x = 0; x < W; ++x) for (int y : {0, H - 1}) todo.push_back(y * W + x);
        for (int y = 0; y < H; ++y) for (int x : {0, W - 1}) todo.push_back(y * W + x);
        while (!todo.empty()) {
            const int p = todo.back();
            todo.pop_back();
            const int x = p % W, y = p / W;
            if (bg[size_t(p)] || !isBackground(x, y))
                continue;
            bg[size_t(p)] = 1;
            if (x > 0) todo.push_back(p - 1);
            if (x < W - 1) todo.push_back(p + 1);
            if (y > 0) todo.push_back(p - W);
            if (y < H - 1) todo.push_back(p + W);
        }
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const QRgb c = sheet.pixel(x, y);
                int a = 255;
                if (bg[size_t(y) * W + x])
                    a = 0;
                else {   // 1 px soft edge next to the background
                    int around = 0;
                    for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                        const int nx = x + dx, ny = y + dy;
                        around += nx >= 0 && nx < W && ny >= 0 && ny < H && bg[size_t(ny) * W + nx];
                    }
                    if (around >= 2)
                        a = 150;
                }
                sheet.setPixel(x, y, qRgba(qRed(c), qGreen(c), qBlue(c), a));
            }
    }

    // ---- 1. Background haze -----------------------------------------------------
    QList<int> border;
    for (int x = 0; x < W; x += 2)
        for (int y : {0, 1, 2, 3, H - 4, H - 3, H - 2, H - 1})
            border << qAlpha(sheet.pixel(x, y));
    for (int y = 0; y < H; y += 2)
        for (int x : {0, 1, 2, 3, W - 4, W - 3, W - 2, W - 1})
            border << qAlpha(sheet.pixel(x, y));
    int cut = qMin(120, percentile(border, 0.9) + 8);
    const int cutArg = args.indexOf("--cut");
    if (cutArg > 0 && cutArg + 1 < args.size())
        cut = args[cutArg + 1].toInt();
    for (int y = 0; y < H; ++y) {
        auto* line = reinterpret_cast<QRgb*>(sheet.scanLine(y));
        for (int x = 0; x < W; ++x) {
            const int a = qAlpha(line[x]);
            const int na = a <= cut ? 0 : qMin(255, (a - cut) * 255 / (255 - cut));
            line[x] = na == 0 ? 0u : qRgba(qRed(line[x]), qGreen(line[x]), qBlue(line[x]), na);
        }
    }
    auto alphaAt = [&](int x, int y) { return qAlpha(reinterpret_cast<const QRgb*>(sheet.constScanLine(y))[x]); };

    // ---- 2. Blobs of solid pixels ---------------------------------------------------
    std::vector<int> label(size_t(W) * H, -1);
    QList<Blob> blobs;
    std::vector<int> stack;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            if (label[size_t(y) * W + x] >= 0 || alphaAt(x, y) <= 40)
                continue;
            const int id = int(blobs.size());
            Blob b;
            int l = x, r = x, t = y, bo = y;
            stack.assign(1, y * W + x);
            label[size_t(y) * W + x] = id;
            while (!stack.empty()) {
                const int p = stack.back();
                stack.pop_back();
                const int px = p % W, py = p / W;
                ++b.area;
                l = qMin(l, px); r = qMax(r, px); t = qMin(t, py); bo = qMax(bo, py);
                const int nx[4] = {px + 1, px - 1, px, px};
                const int ny[4] = {py, py, py + 1, py - 1};
                for (int k = 0; k < 4; ++k)
                    if (nx[k] >= 0 && nx[k] < W && ny[k] >= 0 && ny[k] < H
                        && label[size_t(ny[k]) * W + nx[k]] < 0 && alphaAt(nx[k], ny[k]) > 40) {
                        label[size_t(ny[k]) * W + nx[k]] = id;
                        stack.push_back(ny[k] * W + nx[k]);
                    }
            }
            b.box = QRect(QPoint(l, t), QPoint(r, bo));
            blobs.append(b);
        }

    // Big blobs are characters; the typical one sets the scale.
    QList<int> areas;
    for (const Blob& b : blobs)
        if (b.area > 400)
            areas << b.area;
    const int typicalArea = percentile(areas, 0.75);
    QList<int> frameOf(blobs.size(), -1);
    QList<Frame> frames;
    QList<int> bigWidths;
    for (const Blob& b : blobs)
        if (b.area >= typicalArea / 4)
            bigWidths << b.box.width();
    const int typicalW = percentile(bigWidths, 0.5);

    // Pixel -> frame map; wide blobs are split by x ranges.
    std::vector<int> owner(size_t(W) * H, -1);
    for (int i = 0; i < blobs.size(); ++i) {
        const Blob& b = blobs[i];
        if (b.area < typicalArea / 4)
            continue;
        const int parts = b.box.width() > typicalW * 1.6 ? qMax(2, qRound(double(b.box.width()) / typicalW)) : 1;
        // Column counts of this blob, to cut at the thinnest point.
        QList<int> col(b.box.width(), 0);
        for (int y = b.box.top(); y <= b.box.bottom(); ++y)
            for (int x = b.box.left(); x <= b.box.right(); ++x)
                col[x - b.box.left()] += label[size_t(y) * W + x] == i;
        QList<int> cuts{b.box.left()};
        for (int p = 1; p < parts; ++p) {
            const int guess = b.box.width() * p / parts, span = typicalW / 4;
            int best = guess;
            for (int c = qMax(1, guess - span); c < qMin(b.box.width() - 1, guess + span); ++c)
                if (col[c] < col[best])
                    best = c;
            cuts << b.box.left() + best;
        }
        cuts << b.box.right() + 1;
        // A part with little of the blob is a prop (a rifle, a cape), not a
        // second character: give it back to its neighbour.
        for (int p = 0; p + 1 < cuts.size() && cuts.size() > 2;) {
            int partArea = 0;
            for (int c = cuts[p]; c < cuts[p + 1]; ++c)
                partArea += col[c - b.box.left()];
            if (partArea < b.area / 4)
                cuts.removeAt(p == 0 ? 1 : p);   // merge with the next (or previous) part
            else
                ++p;
        }
        const int finalParts = int(cuts.size()) - 1;
        for (int p = 0; p < finalParts; ++p) {
            Frame f;
            f.box = QRect();
            const int id = int(frames.size());
            for (int y = b.box.top(); y <= b.box.bottom(); ++y)
                for (int x = cuts[p]; x < cuts[p + 1]; ++x)
                    if (label[size_t(y) * W + x] == i) {
                        owner[size_t(y) * W + x] = id;
                        f.box |= QRect(x, y, 1, 1);
                        ++f.area;
                    }
            frames.append(f);
        }
        frameOf[i] = int(frames.size()) - 1;
    }
    // Small pieces join the nearest frame if it is close.
    for (int i = 0; i < blobs.size(); ++i) {
        const Blob& b = blobs[i];
        if (b.area >= typicalArea / 4 || b.area < 6)
            continue;
        int best = -1, bestGap = INT_MAX;
        for (int f = 0; f < frames.size(); ++f) {
            const int g = rectGap(b.box, frames[f].box);
            if (g < bestGap) { bestGap = g; best = f; }
        }
        if (best < 0 || bestGap > typicalW / 3)
            continue;   // a stray speck
        for (int y = b.box.top(); y <= b.box.bottom(); ++y)
            for (int x = b.box.left(); x <= b.box.right(); ++x)
                if (label[size_t(y) * W + x] == i)
                    owner[size_t(y) * W + x] = best;
        frames[best].box |= b.box;
    }
    // Faint edge pixels belong to the frame they touch (3 px reach).
    for (int pass = 0; pass < 3; ++pass) {
        std::vector<int> next = owner;
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                const size_t p = size_t(y) * W + x;
                if (owner[p] >= 0 || alphaAt(x, y) == 0)
                    continue;
                for (const size_t q : {p - 1, p + 1, p - W, p + W})
                    if (owner[q] >= 0) { next[p] = owner[q]; break; }
            }
        owner.swap(next);
    }
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (const int o = owner[size_t(y) * W + x]; o >= 0)
                frames[o].box |= QRect(x, y, 1, 1);

    if (frames.isEmpty()) {   // nothing left after cleaning: don't write an empty pack
        std::fprintf(stderr, "%s: no frames found (background cut %d)\n", qPrintable(args[1]), cut);
        return 1;
    }

    // ---- 3. Reading order, anchors, cells ---------------------------------------------------
    QList<int> heights;
    for (const Frame& f : frames)
        heights << f.box.height();
    const int typicalH = percentile(heights, 0.5);
    std::sort(frames.begin(), frames.end(), [](const Frame& a, const Frame& b) {
        return a.box.bottom() < b.box.bottom();
    });
    // Same row = feet within half a frame height of the row's first frame.
    QList<int> order(frames.size());
    int row = -1, rowFeet = 0;
    for (Frame& f : frames) {
        if (row < 0 || f.box.bottom() - rowFeet > typicalH / 2) { ++row; rowFeet = f.box.bottom(); }
        f.row = row;
    }
    // Remember which frame each pixel belongs to after sorting.
    QList<QRect> boxesBefore;
    std::stable_sort(frames.begin(), frames.end(), [](const Frame& a, const Frame& b) {
        return a.row != b.row ? a.row < b.row : a.box.left() < b.box.left();
    });
    // Rebuild owner ids to the new order by matching boxes.
    QHash<QString, int> idByBox;
    auto key = [](const QRect& r) { return QString("%1,%2,%3,%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()); };
    for (int i = 0; i < frames.size(); ++i)
        idByBox[key(frames[i].box)] = i;
    std::vector<QRect> boxOfOld;   // old id -> box, from the owner map
    {
        int maxId = -1;
        for (int o : owner) maxId = qMax(maxId, o);
        boxOfOld.assign(size_t(maxId + 1), QRect());
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                if (const int o = owner[size_t(y) * W + x]; o >= 0)
                    boxOfOld[size_t(o)] |= QRect(x, y, 1, 1);
    }
    for (int& o : owner)
        if (o >= 0)
            o = idByBox.value(key(boxOfOld[size_t(o)]), -1);

    for (int i = 0; i < frames.size(); ++i) {
        Frame& f = frames[i];
        const int footTop = f.box.bottom() - f.box.height() * 15 / 100;
        long sum = 0, n = 0;
        for (int y = footTop; y <= f.box.bottom(); ++y)
            for (int x = f.box.left(); x <= f.box.right(); ++x)
                if (owner[size_t(y) * W + x] == i && alphaAt(x, y) > 40) { sum += x; ++n; }
        f.anchorX = n ? int(sum / n) : f.box.center().x();
    }
    int halfW = 0, cellH = 0;
    for (const Frame& f : frames) {
        halfW = qMax(halfW, qMax(f.anchorX - f.box.left(), f.box.right() - f.anchorX) + 1);
        cellH = qMax(cellH, f.box.height());
    }
    const int pad = 4, cellW = 2 * halfW + 2 * pad;
    cellH += 2 * pad;
    const int perRow = 10;
    const int rows = (int(frames.size()) + perRow - 1) / perRow;
    QImage atlas(cellW * perRow, cellH * qMax(1, rows), QImage::Format_ARGB32);
    atlas.fill(Qt::transparent);
    QJsonArray list;
    for (int i = 0; i < frames.size(); ++i) {
        const Frame& f = frames[i];
        const QPoint cell((i % perRow) * cellW, (i / perRow) * cellH);
        const int dx = cell.x() + pad + halfW - f.anchorX, dy = cell.y() + cellH - pad - 1 - f.box.bottom();
        for (int y = f.box.top(); y <= f.box.bottom(); ++y)
            for (int x = f.box.left(); x <= f.box.right(); ++x)
                if (owner[size_t(y) * W + x] == i)
                    atlas.setPixel(x + dx, y + dy, sheet.pixel(x, y));
        list.append(QJsonObject{{"i", i}, {"sheetRow", f.row},
                                {"src", QJsonArray{f.box.x(), f.box.y(), f.box.width(), f.box.height()}}});
    }
    QImage contact(atlas.size(), QImage::Format_ARGB32);
    contact.fill(QColor("#E9EFEC"));
    QPainter pc(&contact);
    pc.drawImage(0, 0, atlas);
    pc.setFont(QFont("Segoe UI", 16, QFont::Bold));
    for (int i = 0; i < frames.size(); ++i) {
        const QPoint cell((i % perRow) * cellW, (i / perRow) * cellH);
        pc.setPen(QColor("#C4685C"));
        pc.drawRect(QRect(cell, QSize(cellW - 1, cellH - 1)));
        pc.drawText(cell + QPoint(6, 22), QString("%1 r%2").arg(i).arg(frames[i].row));
    }
    pc.end();

    QDir().mkpath(args[2]);
    atlas.save(args[2] + "/atlas.png");
    contact.scaled(contact.width() / 2, contact.height() / 2, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        .save(args[2] + "/contact.png");
    QFile json(args[2] + "/frames.json");
    json.open(QIODevice::WriteOnly);
    json.write(QJsonDocument(QJsonObject{{"cell", QJsonArray{cellW, cellH}}, {"perRow", perRow},
                                         {"anchor", QJsonArray{cellW / 2, cellH - pad - 1}},
                                         {"backgroundCut", cut}, {"frames", list}})
                   .toJson());
    std::printf("%s: cut=%d rows=%d frames=%d cell=%dx%d\n", qPrintable(QFileInfo(args[1]).baseName()), cut,
                row + 1, int(frames.size()), cellW, cellH);
    return 0;
}

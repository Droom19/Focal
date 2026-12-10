#include "PetArt.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <cmath>

#include "Theme.h"

namespace {

struct PetLook {
    QColor fur, dark, light, accessory;
};

PetLook lookFor(const QString& petId)
{
    if (petId == "pet.cat")   return {QColor("#B9B3AC"), QColor("#8E8780"), QColor("#EBDCD6"), QColor("#C4685C")};
    if (petId == "pet.bear")  return {QColor("#A47E60"), QColor("#7D5D45"), QColor("#D8C0A6"), QColor("#6F8FB0")};
    if (petId == "pet.bunny") return {QColor("#ECE6E1"), QColor("#CFC5BD"), QColor("#F4E9EC"), QColor("#E0A040")};
    return {QColor("#CFA57E"), QColor("#9C7656"), QColor("#F1DECB"), QColor("#C4685C")};   // dog
}

// A rounded limb from 'from' with the given length, rotated by angle (deg, 0 = down).
void limb(QPainter& p, const QPointF& from, double length, double thickness, double angle, const QColor& c)
{
    p.save();
    p.translate(from);
    p.rotate(angle);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(-thickness / 2, -thickness / 2, thickness, length + thickness / 2),
                      thickness / 2, thickness / 2);
    p.restore();
}

} // namespace

namespace PetArt {

void paintHead(QPainter& p, const QRectF& r, const QString& petId, const Face& face, bool shadow)
{
    const PetLook look = lookFor(petId);
    const double w = r.width();
    const QPointF c(r.center().x(), r.top() + w * 0.58);   // head center
    const double head = w * 0.33;
    const QColor ink = Theme::Ink;

    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);

    if (shadow) {
        p.setBrush(QColor(46, 58, 64, 25));
        p.drawEllipse(QPointF(c.x(), r.bottom() - 2), head * 0.9, 4);
    }

    // Ears (behind the head), each twitching a little differently.
    if (petId == "pet.cat") {
        for (int s : {-1, 1}) {
            p.save();
            p.translate(c + QPointF(s * head * 0.55, -head * 0.55));
            p.rotate(s * (8 + face.earWiggle));
            QPainterPath ear;
            ear.moveTo(QPointF(s * head * 0.4, head * 0.3));
            ear.lineTo(QPointF(s * head * 0.2, -head * 0.7));
            ear.lineTo(QPointF(-s * head * 0.4, head * 0.0));
            ear.closeSubpath();
            p.setBrush(look.fur);
            p.drawPath(ear);
            QPainterPath inner;
            inner.moveTo(QPointF(s * head * 0.25, head * 0.15));
            inner.lineTo(QPointF(s * head * 0.15, -head * 0.45));
            inner.lineTo(QPointF(-s * head * 0.15, head * 0.0));
            inner.closeSubpath();
            p.setBrush(QColor("#E9C9CB"));
            p.drawPath(inner);
            p.restore();
        }
    } else if (petId == "pet.bunny") {
        for (int s : {-1, 1}) {
            p.save();
            p.translate(c + QPointF(s * head * 0.38, -head * 0.75));
            p.rotate(s * (12 + face.earWiggle * (s > 0 ? 1.6 : 0.6)));   // one ear flops more
            p.setBrush(look.fur);
            p.drawEllipse(QRectF(-head * 0.24, -head * 1.25, head * 0.48, head * 1.35));
            p.setBrush(QColor("#EBC2C8"));
            p.drawEllipse(QRectF(-head * 0.12, -head * 1.1, head * 0.24, head * 1.05));
            p.restore();
        }
    } else if (petId == "pet.bear") {
        for (int s : {-1, 1}) {
            const QPointF e = c + QPointF(s * head * 0.78, -head * 0.75 + (s > 0 ? face.earWiggle * 0.2 : 0));
            p.setBrush(look.fur);
            p.drawEllipse(e, head * 0.32, head * 0.32);
            p.setBrush(look.light);
            p.drawEllipse(e, head * 0.17, head * 0.17);
        }
    }

    // Head.
    p.setBrush(look.fur);
    p.drawEllipse(c, head, head * 0.92);

    // Dog: floppy ears hanging over the sides, swinging.
    if (petId == "pet.dog" || petId.isEmpty()) {
        for (int s : {-1, 1}) {
            p.save();
            p.translate(c + QPointF(s * head * 0.88, -head * 0.35));
            p.rotate(s * (-14 + face.earWiggle));
            p.setBrush(look.dark);
            p.drawEllipse(QRectF(-head * 0.27, -head * 0.1, head * 0.54, head * 1.05));
            p.restore();
        }
    }
    // Bunny: a little flower on one ear's base.
    if (petId == "pet.bunny") {
        const QPointF f = c + QPointF(head * 0.55, -head * 0.62);
        p.setBrush(look.accessory);
        for (int i = 0; i < 5; ++i)
            p.drawEllipse(f + QPointF(qCos(i * 1.2566) * head * 0.13, qSin(i * 1.2566) * head * 0.13),
                          head * 0.1, head * 0.1);
        p.setBrush(QColor("#FBE3AE"));
        p.drawEllipse(f, head * 0.08, head * 0.08);
    }

    // Muzzle.
    p.setBrush(look.light);
    p.drawEllipse(c + QPointF(0, head * 0.38), head * 0.45, head * 0.32);

    // Eyes: big and shiny, pupils follow the look direction; or "^ ^" when happy.
    for (int s : {-1, 1}) {
        const QPointF eye = c + QPointF(s * head * 0.38, -head * 0.06);
        if (face.happy) {
            p.setPen(QPen(ink, qMax(1.5, w * 0.032), Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(eye.x() - head * 0.15, eye.y() - head * 0.08, head * 0.3, head * 0.26),
                      20 * 16, 140 * 16);
            p.setPen(Qt::NoPen);
        } else if (face.eyeOpen < 0.3) {   // closed: a soft curve
            p.setPen(QPen(ink, qMax(1.2, w * 0.026), Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(eye.x() - head * 0.13, eye.y() - head * 0.12, head * 0.26, head * 0.2),
                      200 * 16, 140 * 16);
            p.setPen(Qt::NoPen);
        } else {
            const QPointF look(face.lookX * head * 0.05, face.lookY * head * 0.04);
            p.setBrush(ink);
            p.drawEllipse(eye + look, head * 0.11, head * 0.14 * face.eyeOpen);
            p.setBrush(QColor(255, 255, 255, 230));   // two sparkles = "alive" eyes
            p.drawEllipse(eye + look + QPointF(head * 0.035, -head * 0.05), head * 0.04, head * 0.04);
            p.drawEllipse(eye + look + QPointF(-head * 0.04, head * 0.04), head * 0.018, head * 0.018);
        }
    }

    // Cheeks: always a little rosy, more when blushing.
    p.setBrush(QColor(232, 140, 150, face.blush ? 150 : 80));
    for (int s : {-1, 1})
        p.drawEllipse(c + QPointF(s * head * 0.64, head * 0.24), head * 0.15, head * 0.09);

    // Nose.
    p.setBrush(ink);
    p.drawEllipse(c + QPointF(0, head * 0.26), head * 0.1, head * 0.07);

    // Mouth: smile, or an open "O" that grows (surprise / yawn).
    const QPointF m = c + QPointF(0, head * 0.38);
    if (face.mouthOpen > 0.05) {
        p.setBrush(QColor("#8C4A50"));
        p.drawEllipse(m + QPointF(0, head * 0.06), head * 0.09 * (0.6 + face.mouthOpen * 0.6),
                      head * 0.12 * face.mouthOpen);
    } else {
        p.setPen(QPen(ink, qMax(1.2, w * 0.022), Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        const double mw = head * (face.happy ? 0.2 : 0.14);
        p.drawArc(QRectF(m.x() - mw, m.y() - mw * 0.6, mw, mw), 180 * 16, 180 * 16);
        p.drawArc(QRectF(m.x(), m.y() - mw * 0.6, mw, mw), 180 * 16, 180 * 16);
        if (face.happy) {   // little tongue
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#E8909A"));
            p.drawEllipse(m + QPointF(0, mw * 0.55), mw * 0.35, mw * 0.3);
        }
    }
    p.restore();
}

void paintFull(QPainter& p, const QRectF& r, const QString& petId, const Pose& pose)
{
    const PetLook look = lookFor(petId);
    const double w = r.width(), h = r.height();
    const double ground = r.bottom() - 2;
    const double cx = r.center().x();

    // Body motion: breathing, step bounce with squash & stretch.
    const double breathe = qSin(pose.time * 2.4) * 0.025;
    const double step = pose.walking ? std::abs(qSin(pose.walkPhase)) : 0.0;
    const double squash = pose.walking ? (1.0 - step) * 0.06 : 0.0;   // squash when the foot lands
    const double low = pose.sitting || pose.sleeping ? 1.0 : 0.0;

    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);

    // Ground shadow.
    p.setBrush(QColor(46, 58, 64, pose.held ? 15 : 40));
    p.drawEllipse(QPointF(cx, ground), w * (0.2 + squash), h * 0.03);

    const double legLen = h * (0.16 - low * 0.06);
    const double hipY = ground - legLen - h * 0.02 - step * h * 0.035;
    const double bodyW = w * 0.34 * (1 + squash + breathe * 0.5);
    const double bodyH = h * 0.27 * (1 - squash + breathe);
    const QPointF body(cx, hipY - bodyH * 0.38);
    const double limbW = w * 0.095;

    // Tail behind the body.
    const QPointF tailBase = body + QPointF(-bodyW * 0.45, bodyH * 0.15);
    const double wag = qSin(pose.time * (petId == "pet.dog" ? 13.0 : 3.5));
    if (petId == "pet.cat") {
        QPainterPath tail(tailBase);
        tail.cubicTo(tailBase + QPointF(-w * 0.18, 0), tailBase + QPointF(-w * 0.2, -h * 0.22 + wag * 3),
                     tailBase + QPointF(-w * 0.1, -h * 0.28 + wag * 5));
        p.setPen(QPen(look.dark, w * 0.055, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(tail);
        p.setPen(Qt::NoPen);
    } else if (petId == "pet.bunny") {
        p.setBrush(Qt::white);
        p.drawEllipse(tailBase, w * 0.075, w * 0.075);
    } else if (petId == "pet.bear") {
        p.setBrush(look.dark);
        p.drawEllipse(tailBase, w * 0.05, w * 0.05);
    } else {   // dog: happy wagging tail
        limb(p, tailBase, h * 0.12, w * 0.06, 130 + wag * 25, look.dark);
    }

    // Legs: two of them. Walking swings them in opposite directions;
    // sitting stretches them forward; held makes them dangle.
    const double swing = pose.walking ? qSin(pose.walkPhase) * 28 : 0.0;
    for (int s : {-1, 1}) {
        const QPointF hip(cx + s * bodyW * 0.22, hipY);
        double angle = s * swing;
        if (low > 0)
            angle = -75 + s * 6;          // legs out in front
        else if (pose.held)
            angle = s * 12 + qSin(pose.time * 8 + s) * 10;   // kicking a little
        limb(p, hip, legLen, limbW * 1.1, angle, s > 0 ? look.fur : look.dark);
    }

    // Body with a light belly.
    p.setBrush(look.fur);
    p.drawEllipse(body, bodyW / 2, bodyH / 2);
    p.setBrush(look.light);
    p.drawEllipse(body + QPointF(bodyW * 0.06, bodyH * 0.1), bodyW * 0.28, bodyH * 0.3);

    // Arms from the shoulders.
    const double armLen = h * 0.13;
    for (int s : {-1, 1}) {
        const QPointF shoulder = body + QPointF(s * bodyW * 0.42, -bodyH * 0.2);
        double angle = s * 18 - s * swing * 0.8;   // swing opposite to the legs
        if (pose.held || pose.cheering || pose.stretching)
            angle = s * 150 + (pose.cheering ? qSin(pose.time * 12 + s) * 15 : 0);   // arms up!
        else if (pose.waving && s > 0)
            angle = 140 + qSin(pose.time * 14) * 25;   // waving hello
        else if (pose.sleeping)
            angle = s * 30;
        limb(p, shoulder, armLen, limbW, angle, s > 0 ? look.fur : look.dark);
    }

    // Accessory around the neck (bandana, collar with bell, scarf).
    if (petId != "pet.bunny") {
        const QPointF neck = body + QPointF(0, -bodyH * 0.42);
        p.setBrush(look.accessory);
        p.drawRoundedRect(QRectF(neck.x() - bodyW * 0.42, neck.y() - h * 0.02, bodyW * 0.84, h * 0.045),
                          h * 0.02, h * 0.02);
        if (petId == "pet.cat") {
            p.setBrush(QColor("#E0A040"));
            p.drawEllipse(neck + QPointF(0, h * 0.035), w * 0.03, w * 0.03);
        } else if (petId == "pet.dog") {
            QPainterPath knot;   // bandana triangle
            knot.moveTo(neck + QPointF(-bodyW * 0.18, 0));
            knot.lineTo(neck + QPointF(bodyW * 0.18, 0));
            knot.lineTo(neck + QPointF(0, h * 0.08));
            knot.closeSubpath();
            p.drawPath(knot);
        } else if (petId == "pet.bear") {   // scarf tail flutters
            limb(p, neck + QPointF(-bodyW * 0.25, 0), h * 0.09, w * 0.05, 20 + qSin(pose.time * 5) * 10,
                 look.accessory);
        }
    }

    // Head on top, tilting and nodding along with the steps.
    const double headSize = w * 0.74;
    const QPointF headCenter = body + QPointF(w * 0.02, -bodyH * 0.45 - headSize * 0.22 + step * h * 0.01
                                              + (pose.sleeping ? h * 0.06 : 0));
    p.save();
    p.translate(headCenter);
    p.rotate(pose.headTilt + (pose.sleeping ? 14 : 0) + (pose.walking ? qSin(pose.walkPhase) * 3 : 0));
    paintHead(p, QRectF(-headSize / 2, -headSize * 0.58, headSize, headSize), petId, pose.face, false);
    p.restore();

    p.restore();
}

} // namespace PetArt

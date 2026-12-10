#pragma once

#include <QRectF>
#include <QString>

class QPainter;

// Vector drawings of the four companions (dog, cat, bear, bunny) as little
// two-legged "chibi" characters, all made with QPainter so they scale cleanly
// and need no image files.
namespace PetArt {

// Facial expression for one frame.
struct Face {
    double eyeOpen = 1.0;     // 1 = open, ~0.1 = closed / blinking
    bool happy = false;       // "^ ^" eyes and a big smile
    double lookX = 0;         // pupils look left/right (-1..1)
    double lookY = 0;         // pupils look up/down (-1..1)
    double mouthOpen = 0;     // 0 = smile, 1 = round "O" (surprise, yawn)
    double earWiggle = 0;     // degrees, twitches the ears
    bool blush = false;       // rosy cheeks
};

// Full-body pose for one frame.
struct Pose {
    Face face;
    double time = 0;          // seconds; drives breathing and the tail
    double walkPhase = 0;     // advances while walking; swings legs and arms
    bool walking = false;
    bool sitting = false;
    bool sleeping = false;
    bool held = false;        // dangling while dragged: arms and legs up
    bool cheering = false;    // arms up, celebrating
    bool waving = false;      // one arm waving hello
    bool stretching = false;  // yawn and stretch before a nap
    double headTilt = 0;      // degrees, curious head tilt
};

// Just the head (used for shop previews).
void paintHead(QPainter& p, const QRectF& rect, const QString& petId,
               const Face& face = Face(), bool shadow = true);

// The whole character facing right, inside rect (mirror the painter to face left).
void paintFull(QPainter& p, const QRectF& rect, const QString& petId, const Pose& pose);

} // namespace PetArt

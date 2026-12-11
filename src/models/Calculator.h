#pragma once

#include <QString>

struct CalcResult {
    bool ok;
    double value;
    QString error;
};

enum class AngleMode { Degrees, Radians };

class Calculator {
public:
    static CalcResult evaluate(const QString& expr, AngleMode mode, double ans = 0.0);
    static QString format(double v);
};

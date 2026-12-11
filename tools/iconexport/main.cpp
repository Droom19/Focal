// iconexport: saves Focal's app icon as a PNG (e.g. for the Discord application).
//   iconexport <out.png> [size=1024] [icon id=icon.classic]
#include <QApplication>
#include <QImage>
#include <QPainter>

#include "Theme.h"
#include "ui/UiHelpers.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 2)
        return 2;
    const int size = args.value(2, "1024").toInt();
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    Ui::paintAppIcon(p, QRectF(0, 0, size, size), Theme::iconColor(args.value(3, "icon.classic")));
    p.end();
    return image.save(args[1]) ? 0 : 1;
}

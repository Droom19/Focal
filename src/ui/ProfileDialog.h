#pragma once

#include "Dialogs.h"
#include "ProfileCard.h"

class QButtonGroup;
class QLineEdit;
class QPlainTextEdit;

// Edit profile: avatar, banner, name, username, note, bio and name color,
// with a live preview of the profile card. Nothing is saved until "Save".
class ProfileDialog : public FocalDialog {
    Q_OBJECT
public:
    explicit ProfileDialog(DataStore* store, QWidget* parent = nullptr);

private:
    void updatePreview();
    QString chooseImage(const QString& title);
    void save();
    static bool samePath(const QString& a, const QString& b);

    DataStore* m_store;
    ProfileCard* m_preview;
    QLineEdit* m_name;
    QLineEdit* m_handle;
    QLineEdit* m_note;
    QPlainTextEdit* m_bio;
    QButtonGroup* m_colors;
    QList<QColor> m_colorList;

    // Pending images: absolute path shown in the preview; "changed" means the
    // user picked a new file or removed the old one.
    QString m_avatarPath, m_bannerPath;
    bool m_avatarChanged = false, m_bannerChanged = false;
};

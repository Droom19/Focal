#include "ProfileDialog.h"

#include <QButtonGroup>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

void addField(QVBoxLayout* layout, const QString& caption, QWidget* field)
{
    layout->addWidget(Ui::label(caption, "muted"));
    layout->addWidget(field);
}

// "Change..." + "Remove" pair for an image.
QHBoxLayout* imageButtons(QPushButton*& change, QPushButton*& remove)
{
    auto* row = new QHBoxLayout;
    change = Ui::button(QObject::tr("Change..."), "secondary");
    remove = Ui::button(QObject::tr("Remove"), "ghost");
    row->addWidget(change);
    row->addWidget(remove);
    row->addStretch();
    return row;
}

} // namespace

ProfileDialog::ProfileDialog(DataStore* store, QWidget* parent)
    : FocalDialog(tr("Edit profile"), parent), m_store(store)
{
    const Profile& p = store->profile;
    m_avatarPath = store->mediaPath(p.avatarFile);
    m_bannerPath = store->mediaPath(p.bannerFile);

    auto* columns = new QHBoxLayout;
    columns->setSpacing(28);
    auto* form = new QVBoxLayout;
    form->setSpacing(8);

    QPushButton *avatarChange, *avatarRemove, *bannerChange, *bannerRemove;
    form->addWidget(Ui::label(tr("Profile picture"), "muted"));
    form->addLayout(imageButtons(avatarChange, avatarRemove));
    form->addWidget(Ui::label(tr("Banner (GIF and animated WebP play!)"), "muted"));
    form->addLayout(imageButtons(bannerChange, bannerRemove));

    m_name = new QLineEdit(store->settings.userName);
    m_handle = new QLineEdit(p.handle);
    m_handle->setPlaceholderText(tr("e.g. only.aless"));
    m_note = new QLineEdit(p.note);
    m_note->setMaxLength(60);
    m_note->setPlaceholderText(tr("What are you working on?"));
    m_bio = new QPlainTextEdit(p.bio);
    m_bio->setFixedHeight(80);
    m_bio->setPlaceholderText(tr("A few words about you"));
    addField(form, tr("Display name"), m_name);
    addField(form, tr("Username"), m_handle);
    addField(form, tr("Status note"), m_note);
    addField(form, tr("About me"), m_bio);

    // Name color: theme swatches plus the accent.
    form->addWidget(Ui::label(tr("Name color"), "muted"));
    auto* colorRow = new QHBoxLayout;
    colorRow->setSpacing(8);
    m_colors = new QButtonGroup(this);
    m_colorList = {QColor("#C98B2E"), Theme::PrimaryDark};
    m_colorList.append(Theme::Swatches);
    for (int i = 0; i < m_colorList.size(); ++i) {
        auto* b = new QPushButton;
        b->setCheckable(true);
        b->setFixedSize(28, 28);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QString("QPushButton{background:%1;border-radius:14px;border:3px solid %2;padding:0;}"
                                 "QPushButton:checked{border:3px solid %3;}")
                             .arg(m_colorList[i].name(), Theme::Background.name(), Theme::Text.name()));
        m_colors->addButton(b, i);
        colorRow->addWidget(b);
        if (m_colorList[i] == p.nameColor)
            b->setChecked(true);
    }
    if (!m_colors->checkedButton())
        m_colors->button(0)->setChecked(true);
    colorRow->addStretch();
    form->addLayout(colorRow);
    form->addStretch();
    columns->addLayout(form, 1);

    // Live preview.
    auto* previewCol = new QVBoxLayout;
    previewCol->addWidget(Ui::label(tr("Preview"), "caption"));
    m_preview = new ProfileCard(store, false, false);
    previewCol->addWidget(m_preview);
    previewCol->addStretch();
    columns->addLayout(previewCol);
    body()->addLayout(columns);

    connect(avatarChange, &QPushButton::clicked, this, [this] {
        const QString path = chooseImage(tr("Choose a profile picture"));
        if (!path.isEmpty()) { m_avatarPath = path; m_avatarChanged = true; updatePreview(); }
    });
    connect(avatarRemove, &QPushButton::clicked, this, [this] {
        m_avatarPath.clear(); m_avatarChanged = true; updatePreview();
    });
    connect(bannerChange, &QPushButton::clicked, this, [this] {
        const QString path = chooseImage(tr("Choose a banner"));
        if (!path.isEmpty()) { m_bannerPath = path; m_bannerChanged = true; updatePreview(); }
    });
    connect(bannerRemove, &QPushButton::clicked, this, [this] {
        m_bannerPath.clear(); m_bannerChanged = true; updatePreview();
    });
    for (QLineEdit* e : {m_name, m_handle, m_note})
        connect(e, &QLineEdit::textChanged, this, &ProfileDialog::updatePreview);
    connect(m_bio, &QPlainTextEdit::textChanged, this, &ProfileDialog::updatePreview);
    connect(m_colors, &QButtonGroup::idClicked, this, &ProfileDialog::updatePreview);

    QPushButton* ok = addButtons(tr("Save"));
    connect(ok, &QPushButton::clicked, this, &ProfileDialog::save);
    updatePreview();
}

QString ProfileDialog::chooseImage(const QString& title)
{
    const QString path = QFileDialog::getOpenFileName(
        this, title, QString(), tr("Images (*.png *.jpg *.jpeg *.gif *.webp *.bmp)"));
    if (path.isEmpty())
        return {};
    if (QImageReader(path).read().isNull()) {
        QMessageBox::warning(this, title, tr("That file couldn't be opened as an image."));
        return {};
    }
    return path;
}

void ProfileDialog::updatePreview()
{
    ProfileView v;
    v.name = m_name->text().trimmed();
    v.handle = m_handle->text().trimmed();
    v.note = m_note->text().trimmed();
    v.bio = m_bio->toPlainText().trimmed();
    v.presence = m_store->profile.presence;
    v.nameColor = m_colorList.value(m_colors->checkedId(), m_colorList.first());
    v.avatarPath = m_avatarPath;
    v.bannerPath = m_bannerPath;
    m_preview->setView(v);
}

void ProfileDialog::save()
{
    Profile& p = m_store->profile;
    const Profile profileBefore = p;
    const QString nameBefore = m_store->settings.userName;
    const bool wasUnsaved = m_store->hasUnsavedChanges();

    // 1) Stage: copy any new image into Focal's folder WITHOUT touching the
    //    profile yet. If any copy fails, undo the copies and stop here.
    QStringList importedFiles;   // new copies, removed again if anything fails
    struct Staged { bool change = false; QString file; };
    auto stage = [&](const QString& current, bool changed, const QString& newPath, const QString& prefix,
                     bool& failed) {
        Staged s;
        if (!changed || samePath(newPath, m_store->mediaPath(current)))
            return s;
        s.change = true;
        if (!newPath.isEmpty()) {
            s.file = m_store->importMedia(newPath, prefix);
            if (s.file.isEmpty())
                failed = true;
            else
                importedFiles << s.file;
        }
        return s;
    };
    bool copyFailed = false;
    const Staged avatar = stage(p.avatarFile, m_avatarChanged, m_avatarPath, "avatar", copyFailed);
    const Staged banner = stage(p.bannerFile, m_bannerChanged, m_bannerPath, "banner", copyFailed);
    if (copyFailed) {
        for (const QString& file : importedFiles)
            m_store->removeMedia(file);
        QMessageBox::warning(this, windowTitle(),
                             tr("An image couldn't be copied (was it moved or deleted?). "
                                "Nothing was changed; pick the image again and retry."));
        return;
    }

    // 2) Apply everything at once.
    QStringList replacedFiles;   // old files to delete once the profile is saved
    if (avatar.change) {
        if (!p.avatarFile.isEmpty())
            replacedFiles << p.avatarFile;
        p.avatarFile = avatar.file;
    }
    if (banner.change) {
        if (!p.bannerFile.isEmpty())
            replacedFiles << p.bannerFile;
        p.bannerFile = banner.file;
    }
    m_store->settings.userName = m_name->text().trimmed();
    p.handle = m_handle->text().trimmed().remove('@');
    p.note = m_note->text().trimmed();
    p.bio = m_bio->toPlainText().trimmed();
    p.nameColor = m_colorList.value(m_colors->checkedId(), m_colorList.first());

    // 3) Save; the rest of the app only hears about the change once it's on disk.
    if (!m_store->save()) {
        // Not saved (a warning follows): undo everything right away and keep
        // the dialog open so nothing is lost.
        p = profileBefore;
        m_store->settings.userName = nameBefore;
        for (const QString& file : importedFiles)
            m_store->removeMedia(file);
        m_store->restoreUnsavedState(wasUnsaved);
        return;
    }
    emit m_store->changed();
    for (const QString& old : replacedFiles)   // safe to delete the replaced images now
        m_store->removeMedia(old);
    accept();
}

bool ProfileDialog::samePath(const QString& a, const QString& b)
{
    if (a.isEmpty() || b.isEmpty())
        return a == b;
    // Compares real files, so different spellings of the same path match.
    const QString ca = QFileInfo(a).canonicalFilePath(), cb = QFileInfo(b).canonicalFilePath();
    return !ca.isEmpty() && ca == cb;
}

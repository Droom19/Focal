#include "Dialogs.h"

#include <QCoreApplication>
#include <QProcess>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QFileDialog>
#include <QFileInfo>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QSlider>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimeEdit>
#include <QVBoxLayout>

#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"
#include "data/DemoData.h"
#include "models/DiscordPresence.h"
#include "models/SoundPlayer.h"
#include "SegmentedControl.h"

namespace {

QSpinBox* spin(int min, int max, int value, const QString& suffix, int step = 1)
{
    auto* s = new QSpinBox;
    s->setRange(min, max);
    s->setSingleStep(step);
    s->setValue(value);
    s->setSuffix(suffix);
    s->setMinimumWidth(110);
    return s;
}

// Adds a small caption above a field.
void addField(QVBoxLayout* layout, const QString& caption, QWidget* field)
{
    layout->addWidget(Ui::label(caption, "muted"));
    layout->addWidget(field);
}

using Ui::dotIcon;

bool confirm(QWidget* parent, const QString& title, const QString& text)
{
    return QMessageBox::question(parent, title, text, QMessageBox::Yes | QMessageBox::Cancel,
                                 QMessageBox::Cancel) == QMessageBox::Yes;
}

} // namespace

// ============================================================ FocalDialog
FocalDialog::FocalDialog(const QString& title, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(title);
    setModal(true);
    m_root = new QVBoxLayout(this);
    m_root->setContentsMargins(28, 24, 28, 24);
    m_root->setSpacing(16);
    m_root->addWidget(Ui::label(title, "section"));

    // The body scrolls when the screen is too small (large interface sizes on
    // laptops); the title and the buttons always stay visible.
    m_bodyWidget = new QWidget;
    m_body = new QVBoxLayout(m_bodyWidget);
    m_body->setContentsMargins(0, 0, 0, 0);
    m_body->setSpacing(8);
    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidget(m_bodyWidget);
    m_root->addWidget(m_scroll, 1);
}

void FocalDialog::fitToScreen()
{
    // Show the whole body when it fits; otherwise as much as the screen allows.
    const QRect area = screen() ? screen()->availableGeometry() : QRect(0, 0, 1366, 728);
    const QSize room = area.size() - QSize(40, 60);
    const QSize body = m_bodyWidget->sizeHint();
    m_scroll->setMinimumSize(qMin(body.width() + 4, room.width() - 80),
                             qMin(body.height() + 4, room.height() - 170));
    setMinimumSize(minimumSize().boundedTo(room));
    adjustSize();
    resize(size().boundedTo(room));

    // Keep the whole frame on screen (it may have grown near the bottom edge).
    QRect frame = frameGeometry();
    frame.moveRight(qMin(frame.right(), area.right()));
    frame.moveBottom(qMin(frame.bottom(), area.bottom()));
    frame.moveLeft(qMax(frame.left(), area.left()));
    frame.moveTop(qMax(frame.top(), area.top()));
    move(frame.topLeft());
}

void FocalDialog::showEvent(QShowEvent* event)
{
    fitToScreen();
    QDialog::showEvent(event);
}

QPushButton* FocalDialog::addButtons(const QString& okText, bool withCancel, QPushButton* extra,
                                     QPushButton* left)
{
    auto* row = new QHBoxLayout;
    if (left)
        row->addWidget(left);
    row->addStretch();
    if (withCancel) {
        QPushButton* cancel = Ui::button(tr("Cancel"), "ghost");
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        row->addWidget(cancel);
    }
    if (extra)
        row->addWidget(extra);
    QPushButton* ok = Ui::button(okText, "primary");
    ok->setDefault(true);
    row->addWidget(ok);
    m_root->addSpacing(6);
    m_root->addLayout(row);
    return ok;
}

// ============================================================ Onboarding
OnboardingDialog::OnboardingDialog(DataStore* store, QWidget* parent)
    : FocalDialog(tr("Welcome to Focal"), parent)
{
    setMinimumWidth(440);
    auto* icon = new QLabel;
    icon->setPixmap(QPixmap(":/icons/focal.png").scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    body()->insertWidget(0, icon);

    QLabel* intro = Ui::label(tr("A calm place to focus, study and plan your days.\n"
                                 "Let's set up two things first."), "muted");
    body()->addWidget(intro);
    body()->addSpacing(8);

    auto* name = new QLineEdit(store->settings.userName);
    name->setPlaceholderText(tr("Your first name"));
    addField(body(), tr("What should we call you?"), name);

    QSpinBox* goal = spin(5, 600, store->settings.dailyGoalMinutes, tr(" min"), 5);
    addField(body(), tr("Daily focus goal (keeps your streak alive)"), goal);
    body()->addWidget(Ui::label(tr("Tip: 50 minutes is two Pomodoros. You can change it later in Settings."),
                                "caption"));

    // A one-time try-out on example data (e.g. to show Focal to a teacher).
    QPushButton* tryIt = Ui::button(tr("Try as a guest"), "ghost");
    tryIt->setToolTip(tr("Explore Focal with example data. Nothing is saved."));
    connect(tryIt, &QPushButton::clicked, this, [this] {
        m_guest = true;
        accept();
    });
    QPushButton* ok = addButtons(tr("Get started"), false, tryIt);
    connect(ok, &QPushButton::clicked, this, [=] {
        store->settings.userName = name->text().trimmed();
        store->settings.dailyGoalMinutes = goal->value();
        store->settings.onboarded = true;
        store->commit();
        accept();
    });
}

// ============================================================ Settings
SettingsDialog::SettingsDialog(DataStore* store, QWidget* parent)
    : FocalDialog(tr("Settings"), parent)
{
    // Never wider than the screen (big interface sizes on small displays).
    const QRect screenArea = screen() ? screen()->availableGeometry() : QRect(0, 0, 1366, 728);
    setMinimumWidth(qMin(500, screenArea.width() - 40));
    const Settings& s = store->settings;

    QVBoxLayout* content = body();   // scrolls on short screens (see FocalDialog)

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(24);
    form->setVerticalSpacing(10);
    form->setLabelAlignment(Qt::AlignLeft);

    auto* name = new QLineEdit(s.userName);
    QSpinBox* goal = spin(5, 600, s.dailyGoalMinutes, tr(" min"), 5);
    QSpinBox* focus = spin(1, 180, s.focusMinutes, tr(" min"));
    QSpinBox* shortBreak = spin(1, 60, s.shortBreakMinutes, tr(" min"));
    QSpinBox* longBreak = spin(1, 90, s.longBreakMinutes, tr(" min"));
    QSpinBox* every = spin(1, 12, s.sessionsBeforeLongBreak, tr(" sessions"));
    auto* sound = new QCheckBox(tr("Play a soft chime when a stage ends"));
    sound->setChecked(s.soundEnabled);

    form->addRow(Ui::label(tr("PROFILE"), "caption"));
    form->addRow(tr("Your name"), name);
    form->addRow(tr("Daily focus goal"), goal);
    form->addRow(Ui::label(QString()));
    form->addRow(Ui::label(tr("POMODORO"), "caption"));
    form->addRow(tr("Focus"), focus);
    form->addRow(tr("Short break"), shortBreak);
    form->addRow(tr("Long break"), longBreak);
    form->addRow(tr("Long break every"), every);
    form->addRow(QString(), sound);

    // Alarm sound: built-in sounds + files the user added, with a preview.
    auto* player = new SoundPlayer(store, this);
    connect(player, &SoundPlayer::playbackFailed, this, [this](const QString& id) {
        QMessageBox::warning(this, tr("Alarm sound"),
                             tr("\"%1\" couldn't be played. Try another file, or pick a built-in sound.")
                                 .arg(SoundPlayer::displayName(id)));
    });
    auto* soundCombo = new QComboBox;
    auto fillSounds = [store, soundCombo](const QString& select) {
        soundCombo->clear();
        for (const QString& id : SoundPlayer::builtInIds())
            soundCombo->addItem(SoundPlayer::displayName(id), id);
        for (const QString& file : store->settings.customSounds)
            soundCombo->addItem(SoundPlayer::displayName("file:" + file) + tr("  (yours)"), "file:" + file);
        soundCombo->setCurrentIndex(qMax(0, soundCombo->findData(select)));
    };
    fillSounds(s.alarmSound);
    auto* volume = new QSlider(Qt::Horizontal);
    volume->setRange(0, 100);
    volume->setValue(s.alarmVolume);
    QPushButton* preview = Ui::iconButton(Ui::Glyph::Play, tr("Preview sound"));
    QPushButton* addSound = Ui::button(tr("Add sound..."), "ghost");
    QPushButton* removeSound = Ui::iconButton(Ui::Glyph::Delete, tr("Remove this sound"));
    auto* soundRow = new QHBoxLayout;
    soundRow->addWidget(soundCombo, 1);
    soundRow->addWidget(preview);
    soundRow->addWidget(removeSound);
    auto* soundBox = new QVBoxLayout;
    soundBox->addLayout(soundRow);
    soundBox->addWidget(addSound, 0, Qt::AlignLeft);
    form->addRow(tr("Alarm sound"), soundBox);
    form->addRow(tr("Volume"), volume);

    // Alarm output: Windows' default, or a specific device (monitor, headset...).
    auto* deviceCombo = new QComboBox;
    auto fillDevices = [deviceCombo](const QString& select) {
        deviceCombo->clear();
        deviceCombo->addItem(tr("System default (follows Windows)"), QString());
        for (const QAudioDevice& device : QMediaDevices::audioOutputs())
            deviceCombo->addItem(device.description(), QString::fromUtf8(device.id()));
        int index = deviceCombo->findData(select);
        if (index < 0 && !select.isEmpty()) {   // saved device is unplugged: keep the choice
            deviceCombo->addItem(tr("Saved device (not connected, uses default)"), select);
            index = deviceCombo->count() - 1;
        }
        deviceCombo->setCurrentIndex(qMax(0, index));
    };
    fillDevices(s.alarmDevice);
    auto* devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, [=] {
        fillDevices(deviceCombo->currentData().toString());   // plugged / unplugged
    });
    form->addRow(tr("Alarm output"), deviceCombo);

    // Appearance: Minimal (calm, light) or Groovy (dark, vibrant, profile-centric).
    form->addRow(Ui::label(QString()));
    form->addRow(Ui::label(tr("APPEARANCE"), "caption"));
    auto* mode = new SegmentedControl;
    mode->addSegment(tr("Minimal"));
    mode->addSegment(tr("Groovy"));
    mode->setCurrentIndex(s.groovy() ? 1 : 0);
    form->addRow(tr("App style"), mode);
    auto* sizeCombo = new QComboBox;
    for (int percent : Theme::InterfaceScales)
        sizeCombo->addItem(QString("%1%").arg(percent), percent);
    sizeCombo->setCurrentIndex(qMax(0, sizeCombo->findData(s.interfaceScale)));
    form->addRow(tr("Interface size"), sizeCombo);
    QLabel* sizeHint = Ui::label(tr("Bigger text and controls for large or 4K screens. "
                                    "Press F11 for full screen."), "caption");
    sizeHint->setWordWrap(true);
    form->addRow(QString(), sizeHint);

    form->addRow(Ui::label(QString()));
    form->addRow(Ui::label(tr("COMPANION"), "caption"));
    form->addRow(Ui::label(tr("Choose your companion in Rewards."), "caption"));
    auto* companionVisible = new QCheckBox(tr("Show my companion"));
    companionVisible->setChecked(s.companionVisible);
    form->addRow(companionVisible);
    auto* companionSize = new QComboBox;
    companionSize->addItem(tr("Small"), 80);
    companionSize->addItem(tr("Medium"), 100);
    companionSize->addItem(tr("Large"), 130);
    companionSize->addItem(tr("Extra large"), 160);
    int nearest = 0;
    for (int i = 1; i < companionSize->count(); ++i) {
        if (qAbs(companionSize->itemData(i).toInt() - s.companionSize)
            < qAbs(companionSize->itemData(nearest).toInt() - s.companionSize))
            nearest = i;
    }
    companionSize->setCurrentIndex(nearest);
    form->addRow(tr("Size"), companionSize);
    auto* companionMovement = new QCheckBox(tr("Let it walk around"));
    companionMovement->setChecked(s.companionMovement);
    form->addRow(companionMovement);
    auto* companionActivity = new QComboBox;
    companionActivity->addItems({tr("Calm"), tr("Normal"), tr("Lively")});
    companionActivity->setCurrentIndex(s.companionIntensity);
    form->addRow(tr("Activity"), companionActivity);
    auto* reduceMotion = new QCheckBox(tr("Reduce motion (still poses, no effects)"));
    reduceMotion->setChecked(s.reduceMotion);
    form->addRow(reduceMotion);

    form->addRow(Ui::label(QString()));
    form->addRow(Ui::label(tr("DISCORD"), "caption"));
    const bool discordAvailable = DiscordPresence::available();
    auto* discordPresence = new QCheckBox(tr("Show my activity on Discord"));
    discordPresence->setChecked(s.discordPresence);
    discordPresence->setEnabled(discordAvailable);
    form->addRow(discordPresence);
    auto* discordShowTimer = new QCheckBox(tr("Show the session timer"));
    discordShowTimer->setChecked(s.discordShowTimer);
    form->addRow(discordShowTimer);
    auto* discordShowNames = new QCheckBox(tr("Show what I'm working on (task and session names)"));
    discordShowNames->setChecked(s.discordShowNames);
    form->addRow(discordShowNames);
    auto* discordHint = Ui::label(discordAvailable
        ? tr("Needs the Discord desktop app. Focal works the same without it.")
        : tr("Discord status isn't set up in this build yet."), "caption");
    discordHint->setWordWrap(true);
    form->addRow(discordHint);

    auto updateDiscordOptions = [discordAvailable, discordShowTimer, discordShowNames](bool checked) {
        discordShowTimer->setEnabled(discordAvailable && checked);
        discordShowNames->setEnabled(discordAvailable && checked);
    };
    updateDiscordOptions(discordPresence->isChecked());
    connect(discordPresence, &QCheckBox::toggled, this, updateDiscordOptions);

    auto updateRemove = [soundCombo, removeSound] {
        removeSound->setEnabled(soundCombo->currentData().toString().startsWith("file:"));
    };
    updateRemove();
    connect(soundCombo, &QComboBox::currentIndexChanged, this, updateRemove);
    connect(preview, &QPushButton::clicked, this, [=] {
        player->play(soundCombo->currentData().toString(), volume->value(),
                     deviceCombo->currentData().toString());
    });
    connect(addSound, &QPushButton::clicked, this, [=] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Add a sound"), QString(), tr("Audio (*.mp3 *.wav *.ogg *.m4a *.flac)"));
        if (path.isEmpty())
            return;
        // Keep the original name readable: sound-<name>-<id>.<ext>
        QString base = QFileInfo(path).completeBaseName();
        base.replace(QRegularExpression("[^A-Za-z0-9 _]"), "_");
        const QString file = store->importMedia(path, "sound-" + base.left(40));
        if (file.isEmpty()) {
            QMessageBox::warning(this, tr("Add a sound"), tr("That file couldn't be copied."));
            return;
        }
        const bool wasUnsaved = store->hasUnsavedChanges();
        store->settings.customSounds << file;
        if (!store->save()) {   // not saved: forget the sound and its copied file
            store->settings.customSounds.removeAll(file);
            store->removeMedia(file);
            store->restoreUnsavedState(wasUnsaved);
            fillSounds(soundCombo->currentData().toString());
            return;
        }
        emit store->changed();
        fillSounds("file:" + file);
        player->play("file:" + file, volume->value(), deviceCombo->currentData().toString());
    });
    connect(removeSound, &QPushButton::clicked, this, [=] {
        const QString id = soundCombo->currentData().toString();
        if (!id.startsWith("file:"))
            return;
        // Save the settings without the sound first; delete the file only if that worked.
        const Settings before = store->settings;
        const bool wasUnsaved = store->hasUnsavedChanges();
        store->settings.customSounds.removeAll(id.mid(5));
        if (store->settings.alarmSound == id)
            store->settings.alarmSound = "builtin:chime";
        if (!store->save()) {   // not saved: put everything back as it was
            store->settings = before;
            store->restoreUnsavedState(wasUnsaved);
            fillSounds(id);
            return;
        }
        emit store->changed();
        store->removeMedia(id.mid(5));
        fillSounds(store->settings.alarmSound);   // back to the saved alarm (Chime if it was this one)
    });
    content->addLayout(form);

    content->addSpacing(8);
    content->addWidget(Ui::divider());
    content->addWidget(Ui::label(tr("DATA"), "caption"));
    auto* dataRow = new QHBoxLayout;
    QPushButton* demo = Ui::button(tr("Reset to demo data"));
    QPushButton* erase = Ui::button(tr("Erase all data"), "danger");
    dataRow->addWidget(demo);
    dataRow->addWidget(erase);
    dataRow->addStretch();
    content->addLayout(dataRow);
    // Opens a separate Focal on example data that saves nothing; this one and
    // your data stay exactly as they are.
    QPushButton* guestSession = Ui::button(tr("Open a guest session"), "ghost");
    guestSession->setToolTip(tr("For showing Focal to someone: example data, nothing is saved, "
                                "your data isn't touched."));
    guestSession->setEnabled(!store->ephemeral());
    connect(guestSession, &QPushButton::clicked, this, [] {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--guest"});
    });
    content->addWidget(guestSession, 0, Qt::AlignLeft);
    QLabel* path = Ui::label(tr("Focal %1 · saved automatically to %2")
                                 .arg(QCoreApplication::applicationVersion(), store->filePath()), "caption");
    path->setWordWrap(true);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    content->addWidget(path);

    connect(demo, &QPushButton::clicked, this, [=] {
        if (confirm(this, tr("Reset to demo data"),
                    tr("Replace all your sessions, cards, habits and tasks with the sample data?"))) {
            DemoData::fill(*store);
            store->commit();
            accept();
        }
    });
    connect(erase, &QPushButton::clicked, this, [=] {
        if (confirm(this, tr("Erase all data"),
                    tr("This permanently deletes all your sessions, cards, habits and tasks. "
                       "Your name and preferences are kept. This cannot be undone."))) {
            store->clearAll();
            store->commit();
            accept();
        }
    });

    QPushButton* ok = addButtons(tr("Save"));
    connect(ok, &QPushButton::clicked, this, [=] {
        Settings& st = store->settings;
        const Settings before = st;
        const bool wasUnsaved = store->hasUnsavedChanges();
        st.userName = name->text().trimmed();
        st.dailyGoalMinutes = goal->value();
        st.focusMinutes = focus->value();
        st.shortBreakMinutes = shortBreak->value();
        st.longBreakMinutes = longBreak->value();
        st.sessionsBeforeLongBreak = every->value();
        st.soundEnabled = sound->isChecked();
        st.alarmSound = soundCombo->currentData().toString();
        st.alarmVolume = volume->value();
        st.alarmDevice = deviceCombo->currentData().toString();
        st.uiMode = mode->currentIndex() == 1 ? "groovy" : "minimal";
        st.interfaceScale = sizeCombo->currentData().toInt();
        st.companionVisible = companionVisible->isChecked();
        st.companionSize = companionSize->currentData().toInt();
        st.companionMovement = companionMovement->isChecked();
        st.companionIntensity = companionActivity->currentIndex();
        st.reduceMotion = reduceMotion->isChecked();
        st.discordPresence = discordPresence->isChecked();
        st.discordShowTimer = discordShowTimer->isChecked();
        st.discordShowNames = discordShowNames->isChecked();
        if (!store->save()) {   // not saved: undo right away and keep the dialog open
            st = before;
            store->restoreUnsavedState(wasUnsaved);
            return;
        }
        emit store->changed();
        accept();
    });
}

// ============================================================ Today reminder
TodayReminderDialog::TodayReminderDialog(DataStore* store, QWidget* parent)
    : FocalDialog(Ui::greeting(store->settings.userName), parent)
{
    setMinimumWidth(420);
    const QDate today = QDate::currentDate();
    const int pending = store->pendingTasksOn(today);
    body()->addWidget(Ui::label(pending == 1 ? tr("You have 1 thing today")
                                             : tr("You have %1 things today").arg(pending), "subtitle"));
    body()->addSpacing(4);

    for (const PlannerTask* t : store->tasksOn(today)) {
        if (t->isDoneOn(today))
            continue;
        auto* row = new QHBoxLayout;
        row->setSpacing(10);
        row->addWidget(Ui::colorDot(store->categoryById(t->categoryId).color));
        row->addWidget(Ui::label(t->title), 1);
        if (t->time.isValid())
            row->addWidget(Ui::label(t->time.toString("HH:mm"), "timepill"));
        body()->addLayout(row);
    }
    body()->addSpacing(4);
    body()->addWidget(Ui::label(tr("One step at a time. You've got this."), "caption"));

    QPushButton* planner = Ui::button(tr("Open planner"), "ghost");
    connect(planner, &QPushButton::clicked, this, [this] { m_openPlanner = true; accept(); });
    QPushButton* ok = addButtons(tr("Got it"), false, planner);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
}

// ============================================================ Name + color
NameColorDialog::NameColorDialog(const QString& title, const QString& name, const QColor& color,
                                 bool withEmoji, const QString& emoji, QWidget* parent)
    : FocalDialog(title, parent)
{
    setMinimumWidth(400);
    m_name = new QLineEdit(name);
    m_name->setPlaceholderText(tr("Name"));
    addField(body(), tr("Name"), m_name);

    if (withEmoji) {
        m_emoji = new QLineEdit(emoji);
        m_emoji->setMaxLength(8);
        m_emoji->setPlaceholderText(tr("Optional, e.g. 💧 (Win + . opens the emoji picker)"));
        addField(body(), tr("Emoji"), m_emoji);
    }

    auto* swatchRow = new QHBoxLayout;
    swatchRow->setSpacing(10);
    m_swatches = new QButtonGroup(this);
    for (int i = 0; i < Theme::Swatches.size(); ++i) {
        const QColor c = Theme::Swatches[i];
        auto* b = new QPushButton;
        b->setCheckable(true);
        b->setFixedSize(32, 32);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QString("QPushButton{background:%1;border-radius:16px;border:3px solid %2;padding:0;}"
                                 "QPushButton:checked{border:3px solid %3;}")
                             .arg(c.name(), Theme::Surface.name(), Theme::Text.name()));
        m_swatches->addButton(b, i);
        swatchRow->addWidget(b);
        if (c == color)
            b->setChecked(true);
    }
    if (!m_swatches->checkedButton())
        m_swatches->button(0)->setChecked(true);
    swatchRow->addStretch();
    body()->addWidget(Ui::label(tr("Color"), "muted"));
    body()->addLayout(swatchRow);

    QPushButton* ok = addButtons(tr("Save"));
    connect(ok, &QPushButton::clicked, this, [this] {
        if (m_name->text().trimmed().isEmpty())
            m_name->setFocus();
        else
            accept();
    });
}

QString NameColorDialog::name() const { return m_name->text().trimmed(); }
QString NameColorDialog::emoji() const { return m_emoji ? m_emoji->text().trimmed() : QString(); }
QColor NameColorDialog::color() const { return Theme::Swatches.value(m_swatches->checkedId()); }

// ============================================================ Card
CardDialog::CardDialog(const QString& title, const QString& question, const QString& answer,
                       QWidget* parent)
    : FocalDialog(title, parent)
{
    setMinimumWidth(460);
    m_question = new QPlainTextEdit(question);
    m_answer = new QPlainTextEdit(answer);
    m_question->setFixedHeight(90);
    m_answer->setFixedHeight(110);
    addField(body(), tr("Question"), m_question);
    addField(body(), tr("Answer"), m_answer);
    QPushButton* ok = addButtons(tr("Save card"));
    connect(ok, &QPushButton::clicked, this, [this] {
        if (this->question().isEmpty() || this->answer().isEmpty())
            QMessageBox::information(this, windowTitle(), tr("Please fill in both the question and the answer."));
        else
            accept();
    });
}

QString CardDialog::question() const { return m_question->toPlainText().trimmed(); }
QString CardDialog::answer() const { return m_answer->toPlainText().trimmed(); }

// ============================================================ Task
TaskDialog::TaskDialog(DataStore* store, const PlannerTask& task, bool isNew, QWidget* parent)
    : FocalDialog(isNew ? tr("New task") : tr("Edit task"), parent), m_task(task)
{
    setMinimumWidth(480);
    m_title = new QLineEdit(task.title);
    m_title->setPlaceholderText(tr("e.g. Finish lab report"));
    addField(body(), tr("Task"), m_title);

    m_category = new QComboBox;
    m_category->addItem(dotIcon(Theme::TextMuted), tr("No category"), QString());
    for (const Category& c : store->categories)
        m_category->addItem(dotIcon(c.color), c.name, c.id);
    m_category->setCurrentIndex(qMax(0, m_category->findData(task.categoryId)));

    m_date = new QDateEdit(task.date);
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat("ddd, MMM d, yyyy");

    auto* row1 = new QHBoxLayout;
    auto* c1 = new QVBoxLayout;
    addField(c1, tr("Category"), m_category);
    auto* c2 = new QVBoxLayout;
    addField(c2, tr("Date"), m_date);
    row1->addLayout(c1, 1);
    row1->addSpacing(12);
    row1->addLayout(c2, 1);
    body()->addLayout(row1);

    m_hasTime = new QCheckBox(tr("At a specific time"));
    m_hasTime->setChecked(task.time.isValid());
    m_time = new QTimeEdit(task.time.isValid() ? task.time : QTime(9, 0));
    m_time->setDisplayFormat("HH:mm");
    m_time->setEnabled(task.time.isValid());
    connect(m_hasTime, &QCheckBox::toggled, m_time, &QWidget::setEnabled);
    m_minutes = spin(0, 600, task.minutes, tr(" min"), 5);
    m_minutes->setSpecialValueText(tr("Not set"));

    auto* row2 = new QHBoxLayout;
    auto* c3 = new QVBoxLayout;
    c3->addWidget(m_hasTime);
    c3->addWidget(m_time);
    auto* c4 = new QVBoxLayout;
    addField(c4, tr("Estimated duration"), m_minutes);
    row2->addLayout(c3, 1);
    row2->addSpacing(12);
    row2->addLayout(c4, 1);
    body()->addLayout(row2);

    m_repeat = new QComboBox;
    m_repeat->addItems({tr("Does not repeat"), tr("Every day"), tr("Every week on..."), tr("Every month")});
    m_repeat->setCurrentIndex(int(task.repeat));
    addField(body(), tr("Repeat"), m_repeat);

    m_weekdayRow = new QWidget;
    auto* days = new QHBoxLayout(m_weekdayRow);
    days->setContentsMargins(0, 0, 0, 0);
    const QLocale en(QLocale::English);
    for (int d = 1; d <= 7; ++d) {
        auto* box = new QCheckBox(en.dayName(d, QLocale::ShortFormat));
        box->setChecked(task.weekdays.contains(d));
        m_weekdays.append(box);
        days->addWidget(box);
    }
    days->addStretch();
    body()->addWidget(m_weekdayRow);
    m_weekdayRow->setVisible(task.repeat == Repeat::Weekly);
    connect(m_repeat, &QComboBox::currentIndexChanged, this, [this](int i) {
        m_weekdayRow->setVisible(i == int(Repeat::Weekly));
        fitToScreen();
    });

    // Existing tasks can be deleted right from the edit dialog.
    QPushButton* remove = nullptr;
    if (!isNew) {
        remove = Ui::button(tr("Delete task"), "danger");
        remove->setIcon(Ui::glyphIcon(Ui::Glyph::Delete, Theme::Danger));
        connect(remove, &QPushButton::clicked, this, [this] {
            m_deleteRequested = true;
            accept();
        });
    }
    QPushButton* ok = addButtons(isNew ? tr("Add task") : tr("Save"), true, nullptr, remove);
    connect(ok, &QPushButton::clicked, this, [this] {
        if (m_title->text().trimmed().isEmpty())
            m_title->setFocus();
        else
            accept();
    });
}

PlannerTask TaskDialog::task() const
{
    PlannerTask t = m_task;
    t.title = m_title->text().trimmed();
    t.categoryId = m_category->currentData().toString();
    t.date = m_date->date();
    t.time = m_hasTime->isChecked() ? m_time->time() : QTime();
    t.minutes = m_minutes->value();
    t.repeat = Repeat(m_repeat->currentIndex());
    t.weekdays.clear();
    if (t.repeat == Repeat::Weekly) {
        for (int i = 0; i < m_weekdays.size(); ++i)
            if (m_weekdays[i]->isChecked())
                t.weekdays.append(i + 1);
        if (t.weekdays.isEmpty())
            t.weekdays.append(t.date.dayOfWeek());
    }
    return t;
}

// ============================================================ Categories
CategoriesDialog::CategoriesDialog(DataStore* store, QWidget* parent)
    : FocalDialog(tr("Categories"), parent), m_store(store)
{
    setMinimumSize(380, 400);
    m_list = new QListWidget;
    body()->addWidget(m_list, 1);

    auto* row = new QHBoxLayout;
    QPushButton* add = Ui::button(tr("Add"));
    add->setIcon(Ui::glyphIcon(Ui::Glyph::Add, Theme::Text));
    QPushButton* edit = Ui::button(tr("Edit"));
    QPushButton* remove = Ui::button(tr("Delete"), "danger");
    row->addWidget(add);
    row->addWidget(edit);
    row->addStretch();
    row->addWidget(remove);
    body()->addLayout(row);

    connect(add, &QPushButton::clicked, this, [this] {
        NameColorDialog dlg(tr("New category"), QString(), Theme::Swatches[3], false, {}, this);
        if (dlg.exec() == QDialog::Accepted) {
            m_store->categories.append({DataStore::newId(), dlg.name(), dlg.color()});
            m_store->commit();
            reload();
        }
    });
    auto editCurrent = [this] {
        int i = m_list->currentRow();
        if (i < 0)
            return;
        const Category original = m_store->categories[i];   // copy: the list may change meanwhile
        NameColorDialog dlg(tr("Edit category"), original.name, original.color, false, {}, this);
        if (dlg.exec() != QDialog::Accepted)
            return;
        for (Category& c : m_store->categories) {
            if (c.id == original.id) {
                c.name = dlg.name();
                c.color = dlg.color();
            }
        }
        m_store->commit();
        reload();
    };
    connect(edit, &QPushButton::clicked, this, editCurrent);
    connect(m_list, &QListWidget::itemDoubleClicked, this, editCurrent);
    connect(remove, &QPushButton::clicked, this, [this] {
        int i = m_list->currentRow();
        if (i < 0)
            return;
        if (confirm(this, tr("Delete category"),
                    tr("Delete \"%1\"? Its tasks are kept, without a category.")
                        .arg(m_store->categories[i].name))) {
            m_store->categories.removeAt(i);
            m_store->commit();
            reload();
        }
    });

    QPushButton* done = addButtons(tr("Done"), false);
    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    reload();
}

void CategoriesDialog::reload()
{
    m_list->clear();
    for (const Category& c : m_store->categories)
        m_list->addItem(new QListWidgetItem(dotIcon(c.color), c.name));
}

// ============================================================ Deep work rating
RatingDialog::RatingDialog(const QString& intention, int minutes, QWidget* parent)
    : FocalDialog(tr("Nice work!"), parent)
{
    setMinimumWidth(440);
    QLabel* summary = Ui::label(tr("You worked %1 on \"%2\".\nHow productive did it feel?")
                                    .arg(Ui::minutesText(minutes), intention), "muted");
    summary->setWordWrap(true);
    body()->addWidget(summary);

    auto* row = new QHBoxLayout;
    m_rating = new QButtonGroup(this);
    for (int r = 1; r <= 5; ++r) {
        QPushButton* b = Ui::button(QString::number(r), "day");
        b->setCheckable(true);
        b->setFixedSize(52, 44);
        m_rating->addButton(b, r);
        row->addWidget(b);
    }
    m_rating->button(3)->setChecked(true);
    row->addStretch();
    body()->addLayout(row);
    auto* hints = new QHBoxLayout;
    hints->addWidget(Ui::label(tr("1 = very distracted"), "caption"));
    hints->addStretch();
    hints->addWidget(Ui::label(tr("5 = in the zone"), "caption"));
    body()->addLayout(hints);

    m_note = new QPlainTextEdit;
    m_note->setPlaceholderText(tr("Optional: what went well, what got in the way?"));
    m_note->setFixedHeight(90);
    addField(body(), tr("Note"), m_note);

    QPushButton* ok = addButtons(tr("Save session"));
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
}

int RatingDialog::rating() const { return m_rating->checkedId(); }
QString RatingDialog::note() const { return m_note->toPlainText().trimmed(); }

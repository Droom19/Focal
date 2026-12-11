#include "DemoData.h"

#include "DataStore.h"
#include "Theme.h"

namespace {

Flashcard card(const QString& q, const QString& a, int dueInDays = 0, int interval = 0)
{
    Flashcard c;
    c.id = DataStore::newId();
    c.question = q;
    c.answer = a;
    c.interval = interval;
    c.due = QDate::currentDate().addDays(dueInDays);
    return c;
}

QDateTime at(int daysAgo, int hour, int minute = 0)
{
    return QDateTime(QDate::currentDate().addDays(-daysAgo), QTime(hour, minute));
}

PlannerTask task(const QString& title, const QString& categoryId, int inDays,
                 QTime time = {}, int minutes = 0)
{
    PlannerTask t;
    t.id = DataStore::newId();
    t.title = title;
    t.categoryId = categoryId;
    t.date = QDate::currentDate().addDays(inDays);
    t.time = time;
    t.minutes = minutes;
    return t;
}

} // namespace

void DemoData::fill(DataStore& store)
{
    store.clearAll();
    const QDate today = QDate::currentDate();

    // ---- Focus history: Pomodoro blocks over the last three weeks --------------
    // Number of 25-minute blocks per day, index = days ago (today is partial).
    const int blocks[] = {1, 3, 2, 4, 2, 3, 2, 0, 2, 1, 4, 3, 0, 2, 1, 3, 0, 2, 2, 0, 1};
    const QStringList labels = {"Linked lists homework", "Calculus review", "C++ project",
                                "Read chapter 7", "Physics problem set"};
    for (int daysAgo = 0; daysAgo < int(std::size(blocks)); ++daysAgo) {
        for (int b = 0; b < blocks[daysAgo]; ++b) {
            FocusSession s;
            s.id = DataStore::newId();
            s.seconds = 25 * 60;
            s.completed = true;
            s.label = labels[(daysAgo + b) % labels.size()];
            s.end = at(daysAgo, 9 + b, 25);
            if (s.end > QDateTime::currentDateTime())   // keep "today" in the past
                s.end = QDateTime::currentDateTime().addSecs(-60 * (b + 1));
            s.start = s.end.addSecs(-s.seconds);
            store.focusSessions.append(s);
        }
    }

    // ---- Deep work ----------------------------------------------------------------
    store.deepWork = {
        {at(1, 16), 50, "Write the report introduction", 4, "Good flow after turning off notifications."},
        {at(2, 15), 75, "Implement the DataStore class", 5, "Best session this week."},
        {at(4, 18), 40, "Study for the calculus quiz", 3, "Got distracted by my phone a couple of times."},
        {at(6, 10), 60, "Design the app screens", 4, ""},
    };

    // ---- Flashcards -----------------------------------------------------------------
    Deck cpp{DataStore::newId(), "C++ Fundamentals", {}};
    cpp.cards = {
        card("What is a pointer?", "A variable that stores the memory address of another object."),
        card("What is a reference?", "An alias for an existing object; it must be initialized and cannot be reseated."),
        card("What does RAII stand for?", "Resource Acquisition Is Initialization: resources are tied to object lifetime."),
        card("What is a virtual function?", "A member function that can be overridden in a derived class and is resolved at run time."),
        card("When is a destructor called?", "Automatically when an object goes out of scope or is deleted."),
        card("What does 'const' after a member function mean?", "The function promises not to modify the object."),
        card("std::vector vs. a C array?", "A vector manages its own memory and can grow; a C array has a fixed size."),
        card("What is a template?", "A blueprint that lets you write generic code for any type."),
        card("What does std::unique_ptr do?", "Owns a heap object exclusively and deletes it automatically.", 2, 3),
        card("Difference between struct and class?", "Only default access: struct members are public, class members are private.", 3, 3),
    };
    Deck capitals{DataStore::newId(), "World Capitals", {}};
    capitals.cards = {
        card("Capital of Canada", "Ottawa"),
        card("Capital of Australia", "Canberra"),
        card("Capital of Japan", "Tokyo", 4, 4),
        card("Capital of Brazil", "Brasília"),
        card("Capital of Kenya", "Nairobi", 1, 1),
    };
    store.decks = {cpp, capitals};

    // ---- Habits (marked on some recent days) ---------------------------------------
    struct HabitSeed { const char* name; const char* emoji; int swatch; int pattern; };
    const HabitSeed seeds[] = {
        {"Drink 2L of water", "💧", 4, 0b1111011},
        {"Read 20 minutes", "📚", 0, 0b1011010},
        {"Exercise", "🏃", 1, 0b0101001},
        {"Sleep before midnight", "🌙", 2, 0b1100110},
    };
    for (const HabitSeed& seed : seeds) {
        Habit h{DataStore::newId(), seed.name, QString::fromUtf8(seed.emoji),
                Theme::Swatches[seed.swatch], {}};
        for (int daysAgo = 0; daysAgo < 21; ++daysAgo)
            if (seed.pattern & (1 << (daysAgo % 7)))
                h.doneDays.insert(today.addDays(-daysAgo));
        store.habits.append(h);
    }

    // ---- Planner ----------------------------------------------------------------------
    const QString cls = store.categories[0].id;
    const QString work = store.categories[1].id;
    const QString personal = store.categories[2].id;

    QList<PlannerTask> list = {
        task("Submit C++ project", cls, 0, {}, 60),
        task("Prepare presentation slides", work, 0, {}, 90),
        task("Data Structures lecture", cls, 0, QTime(9, 0), 90),
        task("Team meeting", work, 0, QTime(16, 0), 60),
        task("Grocery shopping", personal, 1),
        task("Calculus exam", cls, 5, QTime(10, 0), 120),
        task("Dentist appointment", personal, 9, QTime(11, 30), 45),
        task("Send weekly report", work, 3),
        task("Return library books", personal, -2),
    };
    list.last().completed.insert(today.addDays(-2));

    PlannerTask flash = task("Review flashcards", cls, -14, {}, 15);
    flash.repeat = Repeat::Weekly;
    flash.weekdays = {1, 3, 5};   // Monday, Wednesday, Friday
    list.append(flash);

    PlannerTask gym = task("Gym", personal, -14, QTime(18, 0), 60);
    gym.repeat = Repeat::Weekly;
    gym.weekdays = {5, 6};   // Friday and Saturday
    list.append(gym);

    PlannerTask rent = task("Pay rent", personal, 0);
    rent.date = QDate(today.year(), today.month(), 1).addMonths(-1);
    rent.repeat = Repeat::Monthly;
    list.append(rent);

    store.tasks = list;

    // ---- Rewards: enough stars to try the shop right away ---------------------------
    store.rewards.stars = 650;
    store.rewards.totalEarned = 1150;
}

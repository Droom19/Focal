#pragma once

#include <QColor>
#include <QList>
#include <QString>

// Single source of truth for Focal's look: every color, radius and font size
// lives here. Change a value and rebuild to restyle the whole app.
// Color rule 60-30-10: calm base, slate secondary, amber accent.
//
// The base/secondary/accent colors are variables (not constants) because the
// Rewards shop can switch palettes; see applyPalette().
namespace Theme {

// ---- 60% base ---------------------------------------------------------------
inline QColor Background   = QColor("#E9EFEC");  // window background (sage)
inline QColor Surface      = QColor("#F6F8F7");  // cards, panels, sidebar
inline QColor SurfaceAlt   = QColor("#E1E8E5");  // secondary buttons, tracks
inline QColor Input        = QColor("#EEF3F1");  // text fields
inline QColor Divider      = QColor("#DCE4E0");  // thin separators

// ---- 30% secondary (navigation, headers, selection, heatmap) ---------------
inline QColor Primary      = QColor("#5B7A99");
inline QColor PrimaryDark  = QColor("#435D78");
inline QColor PrimarySoft  = QColor("#D5DFE8");
inline QColor PrimaryDeep  = QColor("#3E5468");  // focus card background

// ---- 10% accent (flame, Start, daily goal, main buttons) -------------------
inline QColor Accent       = QColor("#E0A040");
inline QColor AccentHover  = QColor("#D6943A");
inline QColor AccentSoft   = QColor("#F3E2C2");
inline const QColor FlameCore = QColor("#FBE3AE");

// ---- Text and states (also change in Groovy mode) ----------------------------
inline QColor Text       = QColor("#2E3A40");
inline QColor TextMuted  = QColor("#6C7B82");
inline QColor TextOnDark = QColor("#F6F8F7");
inline QColor OnAccent   = QColor("#2E3A40");  // text/icons on accent (primary) buttons
inline QColor Danger     = QColor("#C4685C");  // "Hard" and alerts only
inline QColor DangerSoft = QColor("#F1DCD8");
inline const QColor Star = QColor("#E0A040");  // reward stars
inline const QColor Ink  = QColor("#2E3A40");  // fixed dark ink for drawings (pets, wick)
inline QColor Shadow     = QColor(46, 58, 64, 22);

// ---- Modes ---------------------------------------------------------------------
// Minimal: the calm light look. Groovy: dark, vibrant, profile-centric.
inline bool Groovy = false;

// ---- Candle ----------------------------------------------------------------
inline const QColor Wax        = QColor("#EFEAE0");
inline const QColor WaxShade   = QColor("#D9D2C4");
inline const QColor BreakFlame = QColor("#A9BDD0");  // calmer flame on breaks

// Moderate swatches offered for categories and habits.
inline const QList<QColor> Swatches = {
    QColor("#6F8FB0"), QColor("#7FA88A"), QColor("#9A88B8"),
    QColor("#C99A6B"), QColor("#6FA5A3"), QColor("#C48F9B"),
};

// ---- Typography --------------------------------------------------------------
inline const QString FontFamily  = "Segoe UI";
inline const QString TitleFamily = "Segoe UI";         // page titles ("Today")
inline const QString IconFamily  = "Segoe MDL2 Assets"; // built into Windows 10/11
constexpr int FontSize      = 10;   // pt, body text
constexpr int TitleSize     = 30;   // pt, page titles
constexpr int SectionSize   = 15;   // pt, card titles
constexpr int TimerSize     = 52;   // pt, pomodoro clock

// ---- Shape and spacing -------------------------------------------------------
constexpr int RadiusCard    = 16;
constexpr int RadiusControl = 10;
constexpr int RadiusInput   = 8;
constexpr int PagePadding   = 32;
constexpr int CardPadding   = 22;
constexpr int Gap           = 20;
constexpr int SidebarWidth  = 230;
constexpr int ShadowBlur    = 28;
// Offscreen icons are rendered at this pixel ratio so they stay sharp on
// 4K monitors (up to 400% Windows scaling). Vector drawings scale on their own.
constexpr double RenderScale = 4.0;

// ---- Window size ----------------------------------------------------------------
constexpr int MinWindowWidth  = 960;
constexpr int MinWindowHeight = 620;
// Interface size options (percent), applied when Focal starts.
inline const QList<int> InterfaceScales = {90, 100, 115, 130, 150, 175, 200};

// ---- Palettes (Rewards shop) ---------------------------------------------------
// Each palette only needs four colors; the rest are derived in applyPalette().
struct Palette {
    QString id;
    QColor background, surface, primary, accent;
};
const QList<Palette>& palettes();
// Sets every color token for the mode; in Groovy mode the shop palette only
// tints the secondary and accent colors. Unknown ids use the default palette.
void applyMode(bool groovy, const QString& paletteId);

// ---- App icon colors (Rewards shop) ------------------------------------------------
QColor iconColor(const QString& iconId);

// ---- Profile -------------------------------------------------------------------------
constexpr int ProfileNameSize = 18;   // pt, display name on the profile card
constexpr int BannerHeight    = 300;  // px, banner behind the top of the Today hub
constexpr int BannerOverlap   = 90;   // px of the banner's fade that the cards cover
constexpr int PetLane         = 44;   // px reserved at the bottom of pages for the pet
// Dot color for Presence (Online, Focusing, Away, Do not disturb).
QColor presenceColor(int presence);

// Linear blend between two colors (t = 0 -> a, t = 1 -> b).
QColor mix(const QColor& a, const QColor& b, double t);

// Application-wide Qt style sheet generated from the tokens above.
QString styleSheet();

} // namespace Theme

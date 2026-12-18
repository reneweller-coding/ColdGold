/**
 * @file Achievements.cpp
 * @brief The achievements.
 * @author Rene Weller
 */
#include "Achievements.h"

#include "Steam.h"

#include <cstring>
#include <deque>

namespace coldgold
{

namespace
{

const AchievementS List[] = {
    { "FIRST_JUMP", "Abgehoben", "Lift-off", "Einen Sprung gestanden", "Land a jump on your feet" },
    { "K_POINT", "\xC3\x9C" "ber den K-Punkt", "Past the K point", "Hinter dem K-Punkt gelandet und gestanden",
      "Land beyond the K point and stay up" },
    { "HILL_SIZE", "Hill Size", "Hill size", "Hinter der Hill Size gestanden", "Land beyond the hill size and stay up" },
    { "FLYING_200", "Skiflieger", "Ski flyer", "200 Meter weit gestanden", "Land a 200-metre jump" },
    { "PERFECT_JUMP", "Lehrbuchsprung", "Textbook jump", "Perfekter Absprung und sauberer Telemark",
      "A perfect take-off and a clean telemark" },
    { "JUMP_WIN", "Schanzensieg", "Hill winner", "Einen Skisprung-Wettkampf gewonnen", "Win a ski jumping competition" },
    { "TOUR_WIN", "Tourneesieger", "Tour winner", "Die Tournee \xC3\xBC" "ber vier Schanzen gewonnen", "Win the four-hill tour" },
    { "DOWNHILL_WIN", "Abfahrtsk\xC3\xB6nig", "Downhill king", "Ein Abfahrtsrennen gewonnen", "Win a downhill race" },
    { "GIANT_WIN", "Torj\xC3\xA4" "ger", "Gate keeper", "Einen Riesenslalom gewonnen", "Win a giant slalom" },
    { "BOB_WIN", "Eiskanal", "Ice channel", "Ein Bobrennen gewonnen", "Win a bobsleigh race" },
    { "SKELETON_WIN", "Kopf voran", "Head first", "Ein Skeletonrennen gewonnen", "Win a skeleton race" },
    { "BIATHLON_WIN", "Ausdauer", "Stamina", "Ein Biathlonrennen gewonnen", "Win a biathlon race" },
    { "BIATHLON_CLEAN", "Null Fehler", "Clean sheet", "Ein Biathlonrennen ohne Fehlschuss", "A biathlon race without a miss" },
    { "CURLING_WIN", "Hammer", "Hammer", "Ein Curlingspiel gewonnen", "Win a curling game" },
    { "GAMES_GOLD3", "Goldregen", "Golden rain", "Drei Goldmedaillen bei einmal Winterspielen", "Three golds in one winter games" },
    { "GAMES_HERO", "Medaillenspiegel", "Top of the table", "Winterspiele an der Spitze des Medaillenspiegels beendet",
      "Finish the winter games top of the medal table" },
    // The nine newer sports: a first win and one or two things only a good run shows.
    { "SLALOM_WIN", "Kurvenk\xC3\xB6nig", "Turn king", "Einen Slalom gewonnen", "Win a slalom" },
    { "SLALOM_CLEAN", "Sauber durch", "Clean through", "Einen Slalomlauf ohne Stangenber\xC3\xBChrung",
      "A slalom run without touching a pole" },
    { "SLALOM_RHYTHM", "Im Takt", "On the beat", "Neun von zehn Kanten eines Slalomlaufs im Takt",
      "Nine of ten edges of a slalom run on the beat" },
    { "PARALLEL_WIN", "Duellsieger", "Duel winner", "Einen Parallelslalom gewonnen", "Win a parallel slalom" },
    { "PARALLEL_PHOTO", "Fotofinish", "Photo finish", "Ein Duell mit weniger als 0,05 s Vorsprung gewonnen",
      "Win a duel by less than 0.05 s" },
    { "PARALLEL_CLEAN", "Glatter Lauf", "Smooth heat", "Ein Duell ohne Stangenber\xC3\xBChrung gefahren",
      "Ski a duel without touching a pole" },
    { "SKICROSS_WIN", "Cross-Champion", "Cross champion", "Ein Skicross-Turnier gewonnen", "Win a ski cross cup" },
    { "SKICROSS_PHOTO", "Nase vorn", "Nose ahead", "Einen Lauf im Fotofinish als Erster beendet",
      "Be first over the line in a photo finish" },
    { "SPEEDSKATE_WIN", "Eisk\xC3\xB6nig", "Ice king", "Ein Eisschnelllauf-Rennen gewonnen", "Win a speed skating race" },
    { "SPEEDSKATE_RHYTHM", "Im Schritt", "In stride", "Neun von zehn Schritten im Takt (mindestens 20 Schritte)",
      "Nine of ten pushes on the beat (at least 20 pushes)" },
    { "SHORTTRACK_WIN", "Pulkf\xC3\xBChrer", "Pack leader", "Ein Shorttrack-Turnier gewonnen", "Win a short track event" },
    { "SHORTTRACK_CLEAN", "Fairer Sieger", "Fair winner", "Einen Lauf ohne Strafe und Sturz gewonnen",
      "Win a heat without a penalty or a fall" },
    { "SHORTTRACK_COMEBACK", "Aufholjagd", "Comeback", "Einen Lauf gewonnen, nachdem du Letzter warst",
      "Win a heat after being last" },
    { "AERIALS_WIN", "Hoch hinaus", "Sky high", "Einen Aerials-Wettbewerb gewonnen", "Win an aerials contest" },
    { "AERIALS_STICK", "Steht wie ein Baum", "Stuck it", "Eine Landung ohne Hand mit Richtersumme ab 24",
      "A landing without a hand and a judges' sum of 24 or more" },
    { "AERIALS_TRIPLE", "Dreifacher", "Triple flip", "Einen Dreifachsalto gestanden", "Stand a triple somersault" },
    { "MOGULS_WIN", "Buckelk\xC3\xB6nig", "Mogul master", "Einen Buckelpisten-Wettbewerb gewonnen", "Win a moguls contest" },
    { "MOGULS_CLEAN", "Wie auf Schienen", "On rails", "Einen Lauf ohne Sturz und ohne Patzer",
      "A run without a fall or a stumble" },
    { "MOGULS_AIRS", "Luftakrobat", "Air acrobat", "Beide Spr\xC3\xBCnge eines Laufs gestanden",
      "Stand both jumps of a run" },
    { "SKIMO_WIN", "Gipfelst\xC3\xBCrmer", "Summit sprinter", "Einen Skibergsteigen-Sprint gewonnen",
      "Win a ski mountaineering sprint" },
    { "SKIMO_CHANGE", "Blitzwechsel", "Quick change", "Einen Wechsel perfekt gemeistert",
      "Do a transition perfectly" },
    { "SKIMO_CLEAN", "Saubere Arbeit", "Clean work", "Alle Spitzkehren und Wechsel eines Laufs fehlerfrei",
      "Every kick turn and transition of a run without a flaw" },
    { "EISSTOCK_WIN", "Stocksieger", "Stock winner", "Ein Eisstockspiel gewonnen", "Win an Eisstock game" },
    { "EISSTOCK_FULL", "Volle Kehre", "Full Kehre", "Eine Kehre mit allen vier St\xC3\xB6" "cken n\xC3\xA4her an der Daube",
      "A Kehre with all four stocks nearer the Daube" },
    { "EISSTOCK_TEN", "Dreimal Zehn", "Three tens", "Im Zielschie\xC3\x9F" "en dreimal zehn Punkte mit einem Stock",
      "Three ten-point shots in the target shooting" },
    // The sprint, big air and halfpipe.
    { "XCSPRINT_WIN", "Sprintk\xC3\xB6nig", "Sprint king", "Einen Langlauf-Sprint gewonnen", "Win a cross-country sprint" },
    { "XCSPRINT_FINAL", "Im Finale", "Into the final", "Das Finale eines Langlauf-Sprints erreicht", "Reach the final of a cross-country sprint" },
    { "XCSPRINT_QUAL", "Schnellster Prolog", "Fastest prologue", "Den Prolog eines Sprints als Schnellster beendet",
      "Be the fastest of a sprint's prologue" },
    { "BIGAIR_WIN", "Himmelst\xC3\xBCrmer", "Sky champion", "Ein Big-Air-Finale gewonnen", "Win a big air final" },
    { "BIGAIR_STICK", "Wie angeklebt", "Glued to the snow", "Einen Sprung mit fast perfekter Landung gestanden",
      "Stand a jump with a near-perfect landing" },
    { "BIGAIR_1080", "Dreimal rum", "Three turns", "Einen Dreifach-Dreher (1080) gestanden", "Land a triple turn (1080)" },
    { "HALFPIPE_WIN", "Pipe-Meister", "Pipe master", "Ein Halfpipe-Finale gewonnen", "Win a halfpipe final" },
    { "HALFPIPE_ALLHITS", "Alles gestanden", "Every hit landed", "Alle Tricks eines Halfpipe-Laufs gestanden",
      "Land every hit of a halfpipe run" },
    { "HALFPIPE_HIGH", "\xC3\x9C" "ber die Kante", "Over the lip", "Einen Trick so hoch wie f\xC3\xBCr die volle Amplitude",
      "A hit as high as full amplitude needs" },
    // Snowboard cross and slopestyle.
    { "SBX_WIN", "Brett vorn", "Board first", "Ein Snowboardcross-Finale gewonnen", "Win a snowboard cross final" },
    { "SBX_PHOTO", "Um eine Brettl\xC3\xA4nge", "By a board's length", "Einen Snowboardcross-Lauf im Fotofinish als Erster beendet",
      "Win a snowboard cross heat in a photo finish" },
    { "SLOPESTYLE_WIN", "Parkk\xC3\xB6nig", "King of the park", "Ein Slopestyle-Finale gewonnen", "Win a slopestyle final" },
    { "SLOPESTYLE_FULL", "Volle Linie", "Full line", "Einen Slopestyle-Lauf auf der vollen Linie ohne Sturz gestanden",
      "Ride a slopestyle run on the full line without a fall" },
    // Figure skating.
    { "FIGSKATE_CLEAN", "Sauber gestanden", "Clean skate", "Ein Kurzprogramm oder eine K\xC3\xBCr ohne Sturz, jeder Sprung sauber gelandet",
      "Skate a short programme or a free skating with every jump landed clean" },
    { "FIGSKATE_QUAD", "Vierfach!", "Quad!", "Einen Vierfachsprung voll gedreht und sauber gelandet", "Land a fully rotated quadruple jump clean" },
    { "FIGSKATE_WIN", "Gold auf dem Eis", "Gold on the ice", "Einen Eiskunstlauf-Wettbewerb gewonnen", "Win a figure skating competition" },
    // The team formats, the career and the party evening.
    { "TEAM_WIN", "Mannschaftsgeist", "Team spirit", "Ein Team-Format gewonnen (Teamspringen, Skicross-Team, Teamverfolgung, Mixed-Staffel)",
      "Win a team format (team jumping, ski cross team, team pursuit, mixed relay)" },
    { "CAREER_GOAL", "Zielstrebig", "On target", "Ein Sponsorenziel der Karriere erreicht", "Reach a sponsor's goal in the career" },
    { "CAREER_CUP", "Gesamtweltcup-Sieger", "Overall winner", "In der Karriere einen Gesamtweltcup gewonnen", "Win an overall World Cup in the career" },
    { "CAREER_DUEL", "Rivalenschreck", "Rival tamer", "Gegen einen Rivalen zehnmal vorn gelegen", "Finish ahead of one rival ten times" },
    { "PARTY_EVENING", "Gastgeber", "Host", "Einen Winterabend bis zum Ende gespielt", "Play a winter evening to its end" },
    { "PARTY_FULL", "Volles Haus", "Full house", "Einen Winterabend mit vier Spielern gespielt", "Play a winter evening with four players" },
    { "PARTY_JOKER", "Joker gestochen", "Joker trumps", "Ein Ereignis mit dem Joker gewonnen", "Win an event with the joker" },
};

bool              g_enabled = true;   ///< not in the demo
std::deque<int>   g_toasts;           ///< new ones to show

}   // namespace

const AchievementS *achievements()
{
    return List;
}

int achievementCount()
{
    return static_cast<int>( sizeof( List ) / sizeof( List[0] ) );
}

void achievementsEnable( bool on )
{
    g_enabled = on;
}

bool unlockAchievement( SettingsS &s, const char *id )
{
    if ( !g_enabled ) return false;
    int index = -1;
    for ( int i = 0; i < achievementCount(); ++i )
        if ( std::strcmp( List[i].m_id, id ) == 0 ) index = i;
    if ( index < 0 || !s.m_achievements.insert( id ).second ) return false;
    g_toasts.push_back( index );
    steamUnlock( id );
    return true;
}

bool nextAchievementToast( int &index )
{
    if ( g_toasts.empty() ) return false;
    index = g_toasts.front();
    g_toasts.pop_front();
    return true;
}

}   // namespace coldgold

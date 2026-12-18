/**
 * @file GameCareer.cpp
 * @brief The career's screens and how they run the games' machinery: the slots, making an athlete (main sport and side
 *        sports), the hub between two races (the calendar that travels from nation to nation, form, skills with a training
 *        focus, standing, the newspaper's ticker), the result of an event (its table with the rivals, the headline, the
 *        duels, the sponsors' goals), the goals and rivals page, the end of a season and the retirement. The rules and the
 *        file are in Career.cpp, the pool of events in CareerPool.cpp, the story in CareerNews.cpp; the races themselves
 *        are the World Cup season's (startGamesEvent, finishGamesEvent).
 * @author Rene Weller
 */
#include "Game.h"

#include "Achievements.h"
#include "Athletes.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Nations.h"
#include "Race.h"
#include "SportRegistry.h"
#include "Steam.h"

#include <algorithm>

namespace coldgold
{

namespace
{

const Color Ink = { 250, 250, 252, 255 };     ///< text
const Color Dim = { 190, 200, 215, 255 };     ///< secondary text
const Color Accent = { 255, 196, 40, 255 };   ///< highlight
const Color Panel = { 10, 18, 34, 225 };      ///< panels

/** @brief A colour with another alpha. */
Color fade( Color c, float a )
{
    c.a = static_cast<unsigned char>( clampf( a, 0.0f, 1.0f ) * static_cast<float>( c.a ) );
    return c;
}

/** @brief A tick mark (the font has no check mark): `size` is the height of the text it stands beside. */
void drawTick( float x, float y, float size, Color c )
{
    DrawLineEx( { x + size * 0.08f, y + size * 0.58f }, { x + size * 0.38f, y + size * 0.86f }, size * 0.11f, c );
    DrawLineEx( { x + size * 0.38f, y + size * 0.86f }, { x + size * 0.92f, y + size * 0.22f }, size * 0.11f, c );
}

/** @brief A small triangle (pointing up or down) round a centre. */
void drawTri( float cx, float cy, float r, bool up, Color c )
{
    if ( up )
        DrawTriangle( { cx, cy - r }, { cx - r, cy + r }, { cx + r, cy + r }, c );
    else
        DrawTriangle( { cx - r, cy - r }, { cx, cy + r }, { cx + r, cy - r }, c );
}

/** @brief A small diamond (marks the training focus). */
void drawDiamond( float cx, float cy, float r, Color c )
{
    DrawTriangle( { cx, cy - r }, { cx - r, cy }, { cx + r, cy }, c );
    DrawTriangle( { cx - r, cy }, { cx, cy + r }, { cx + r, cy }, c );
}

/** @return where a race of the calendar takes place */
std::string placeOf( const CalEventS &ev )
{
    return careerPlaceName( ev.m_discipline, ev.m_place );
}

/** @return a difficulty's name */
const char *diffName( int index )
{
    return index <= 0 ? L( "Einsteiger", "Beginner" ) : index == 1 ? L( "Normal", "Normal" ) : L( "Profi", "Expert" );
}

/** @return the form in words */
const char *formWord( float f )
{
    return f < 0.30f ? L( "schlecht", "poor" ) : f < 0.45f ? L( "durchwachsen", "so-so" ) : f < 0.65f ? L( "normal", "normal" )
                                                          : f < 0.85f ? L( "gut", "good" ) : L( "Topform", "peak form" );
}

/** @return a label for how a race counts */
const char *kindWord( CalKindE k )
{
    return k == CalKindE::WORLDS ? L( "WM", "Worlds" ) : k == CalKindE::GAMES ? L( "Spiele", "Games" ) : "";
}

/** @brief A bar, filled from the left. */
void bar( float x, float y, float w, float h, float frac, Color fill )
{
    DrawRectangleRounded( { x, y, w, h }, 0.5f, 4, { 255, 255, 255, 40 } );
    if ( frac > 0.0f ) DrawRectangleRounded( { x, y, std::max( h, w * clampf( frac, 0.0f, 1.0f ) ), h }, 0.5f, 4, fill );
}

/** @brief The list of disciplines a main discipline is chosen from (an all-rounder first). */
std::vector<int> mainChoices()
{
    std::vector<int> out = { -1 };
    for ( int d : careerSports() ) out.push_back( d );
    return out;
}

/** @return the players' name list for a body */
std::vector<std::string> nameList( bool female )
{
    std::vector<std::string> out;
    for ( const AthleteS &a : pickAthletes( female, 24, 11u ) ) out.push_back( a.m_name );
    return out;
}

/** @return a text in lines of at most `width` pixels (the words are kept whole) */
std::vector<std::string> wrapLines( const Ui &ui, const std::string &text, float width, float size )
{
    std::vector<std::string> lines;
    std::string              line;
    size_t                   i = 0;
    while ( i < text.size() )
    {
        size_t e = text.find( ' ', i );
        if ( e == std::string::npos ) e = text.size();
        const std::string word = text.substr( i, e - i );
        const std::string tryLine = line.empty() ? word : line + " " + word;
        if ( !line.empty() && ui.width( tryLine, size ) > width )
        {
            lines.push_back( line );
            line = word;
        }
        else
            line = tryLine;
        i = e + 1;
    }
    if ( !line.empty() ) lines.push_back( line );
    return lines;
}

}   // namespace

const GamesEventS *Game::program() const
{
    static std::vector<GamesEventS> series;
    if ( m_party )
    {
        series.clear();
        for ( const PartyEventS &e : m_partyData.m_events ) series.push_back( { e.m_discipline, e.m_place } );
        return series.data();
    }
    if ( m_career )
    {
        series.clear();
        for ( const CalEventS &e : m_careerCal ) series.push_back( { e.m_discipline, e.m_place } );
        return series.data();
    }
    return m_season ? SeasonProgram : m_gamesGrand ? GamesGrandProgram : GamesProgram;
}

int Game::programSize() const
{
    return m_party ? static_cast<int>( m_partyData.m_events.size() )
           : m_career ? static_cast<int>( m_careerCal.size() )
           : m_season ? SeasonEvents
                      : m_gamesGrand ? GamesGrandEvents : GamesEvents;
}

void Game::careerReadSlots()
{
    for ( int i = 0; i < CareerSlots; ++i )
    {
        m_careerSlots[i] = CareerS();
        loadCareer( i, m_careerSlots[i] );
    }
}

void Game::careerLooksToSettings()
{
    // A look a sponsor's goal gave is the athlete's for good: the menu's looks list it, the other modes wear it too.
    for ( int bit = 0; bit < 4; ++bit )
        if ( ( m_careerData.m_goalLooks & ( 1 << bit ) ) != 0 ) m_settings.m_stats["goal_look:" + std::to_string( 8 + bit )] = 1.0f;
}

void Game::openCareer()
{
    careerReadSlots();
    m_careerScreen = 1;
    m_careerItem = 0;
    m_careerAsk = false;
    for ( int i = CareerSlots - 1; i >= 0; --i )
        if ( m_careerSlots[i].m_used ) m_careerItem = i;
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
    // For the screenshots: --career create|hub|huball|result|goals|season|retired go further by themselves.
    const std::string &want = m_launch.m_career;
    if ( want == "create" )
        careerCreate( 0 );
    else if ( want == "hub" || want == "huball" || want == "result" || want == "goals" || want == "season" || want == "retired" )
    {
        if ( !m_careerSlots[0].m_used )
        {
            // A made-up athlete with some seasons behind her, so the screens have something to show.
            CareerS c;
            c.m_name = "Mara Lindner";
            c.m_nation = "AUT";
            c.m_female = true;
            c.m_look = 1;
            c.m_seed = 21u;
            c.m_main = want == "huball" || want == "season" || want == "retired" ? -1 : D_SLALOM;
            if ( c.m_main >= 0 ) c.m_sides = { D_BIGAIR, D_SPEEDSKATE };
            careerBegin( c );
            const int seasons = want == "retired" ? CareerSeasons : 3;
            for ( int sIdx = 0; sIdx < seasons; ++sIdx )
            {
                while ( !careerSeasonOver( c ) )
                {
                    const int pl = 1 + ( static_cast<int>( c.m_event * 5 + sIdx * 3 ) % 9 );
                    if ( c.m_event % 3 == 0 ) careerTrained( c, true );
                    careerResult( c, pl, 24 );
                }
                careerEndSeason( c );
            }
            c.m_focus = c.m_main >= 0 ? skillOfDiscipline( c.m_main ) : SK_AIR;
            if ( want == "hub" || want == "huball" || want == "result" || want == "goals" )
            {
                // Put the first races of the season in: results to look at.
                c.m_event = 0;
                c.m_places.clear();
                c.m_points = 0;
                for ( CareerRivalS &r : c.m_rivals ) r.m_points = 0;
                for ( int k = 0; k < 5; ++k ) careerResult( c, 1 + ( k * 2 ) % 6, 24 );
            }
            m_careerSlots[0] = c;
            saveCareer( 0, c );
        }
        m_careerSlot = 0;
        m_careerData = m_careerSlots[0];
        careerRun();
        m_careerScreen = m_careerData.m_retired ? 5 : careerSeasonOver( m_careerData ) ? 4 : 3;
        if ( want == "result" && m_careerScreen == 3 )
        {
            // The result of one more race, with the goals' progress and a look just unlocked.
            careerResult( m_careerData, 1, 24 );
            m_careerScreen = 6;
            m_careerNext = 3;
        }
        if ( want == "goals" && m_careerScreen == 3 ) m_careerScreen = 7;
        if ( want == "season" && m_careerScreen == 3 )
        {
            while ( !careerSeasonOver( m_careerData ) ) careerResult( m_careerData, 2, 12 );
            careerRun();
            m_careerScreen = 4;
        }
    }
}

void Game::careerRun()
{
    // The games' machinery with this season's calendar; the athlete's body, look and difficulty are the settings now.
    if ( !m_games )
        startGames();
    else
    {
        m_state = StateE::GAMES;
        m_podiums.clear();
    }
    m_season = true;
    m_career = true;
    m_gamesGrand = false;
    m_careerCal = careerCalendar( m_careerData );
    m_gamesStage = std::min( m_careerData.m_event, static_cast<int>( m_careerCal.size() ) );
    m_gamesSeed = m_careerData.m_seed * 7u + static_cast<unsigned>( m_careerData.m_season ) * 131u + 1u;
    if ( !m_careerKept )
    {
        m_careerKept = true;
        m_careerKeep[0] = m_settings.m_female ? 1 : 0;
        m_careerKeep[1] = m_settings.m_design;
        m_careerKeep[2] = m_settings.m_difficulty;
        m_careerKeep[3] = m_settings.m_players;
    }
    m_settings.m_female = m_careerData.m_female;
    m_settings.m_design = m_careerData.m_look;
    m_settings.m_difficulty = m_careerData.m_difficulty;
    m_settings.m_players = 1;
    Race::setPlayerName( m_careerData.m_name );
    careerLooksToSettings();
    m_careerItem = 0;
    m_careerAsk = false;
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
}

void Game::careerRestore()
{
    setCareerBoost( CareerBoostS() );
    Race::setPlayerName( "" );
    m_career = false;
    if ( m_careerKept )
    {
        m_settings.m_female = m_careerKeep[0] != 0;
        m_settings.m_design = m_careerKeep[1];
        m_settings.m_difficulty = m_careerKeep[2];
        m_settings.m_players = m_careerKeep[3];
        m_careerKept = false;
    }
}

void Game::careerSave()
{
    m_careerSlots[m_careerSlot] = m_careerData;
    saveCareer( m_careerSlot, m_careerData );
}

void Game::careerLeave()
{
    if ( m_careerData.m_used ) careerSave();
    if ( m_games ) endGames();
    careerRestore();
    m_careerScreen = 0;
    m_settings.m_discipline = D_CAREER;
    m_state = StateE::TITLE;
    m_stateTime = 0.0f;
    m_menuItem = 1;
}

void Game::careerCreate( int slot )
{
    m_careerSlot = slot;
    m_create = CareerS();
    m_create.m_female = m_settings.m_female;
    m_create.m_difficulty = std::clamp( m_settings.m_difficulty, 0, 2 );
    m_create.m_nation = nationAt( 0 ).m_code;
    m_create.m_seed = ( m_round * 17u + static_cast<unsigned>( m_time * 100.0f ) ) | 1u;
    m_createName = 0;
    m_createTyped = false;
    m_create.m_name = nameList( m_create.m_female )[0];
    m_createMain = 0;
    m_createSide[0] = m_createSide[1] = 0;
    m_createRow = 0;
    m_careerScreen = 2;
    m_stateTime = 0.0f;
    while ( GetCharPressed() != 0 ) {}   // nothing typed before this screen
}

void Game::careerBeginNew()
{
    m_careerData = m_create;
    m_careerData.m_name = careerCleanName( m_careerData.m_name );
    if ( m_careerData.m_name.empty() ) m_careerData.m_name = "Alex";
    const std::vector<int> mains = mainChoices();
    m_careerData.m_main = mains[static_cast<size_t>( std::clamp( m_createMain, 0, static_cast<int>( mains.size() ) - 1 ) )];
    m_careerData.m_sides.clear();
    for ( int k = 0; k < CareerMaxSides; ++k )
    {
        const int at = std::clamp( m_createSide[k], 0, static_cast<int>( mains.size() ) - 1 );
        if ( at > 0 ) m_careerData.m_sides.push_back( mains[static_cast<size_t>( at )] );
    }
    careerBegin( m_careerData );
    m_settings.count( "careers" );
    careerSave();
    careerRun();
    m_careerScreen = 3;
}

bool Game::careerDrillOf( std::string *name ) const
{
    if ( !m_career || m_gamesStage >= static_cast<int>( m_careerCal.size() ) ) return false;
    const int d = m_careerCal[m_gamesStage].m_discipline;
    if ( d == D_JUMP )
    {
        if ( name ) *name = L( "Absprung \xC3\x97" "10", "take-off \xC3\x97" "10" );
        return true;
    }
    if ( !hasDrill( d ) ) return false;
    if ( name ) *name = std::string( disciplineName( d ) );
    return true;
}

void Game::careerStartEvent()
{
    if ( m_gamesStage >= static_cast<int>( m_careerCal.size() ) ) return;
    setCareerBoost( careerBoostFor( m_careerData, m_careerCal[m_gamesStage].m_discipline ) );
    m_careerNews.clear();
    m_careerJumps = 0;
    m_careerPerfectEnd = 0;
    m_careerPerfectAll = true;
    startGamesEvent();
}

void Game::careerTrain()
{
    if ( !careerDrillOf() ) return;
    const CalEventS &ev = m_careerCal[m_gamesStage];
    setCareerBoost( careerBoostFor( m_careerData, ev.m_discipline ) );
    if ( ev.m_discipline == D_JUMP )
    {
        const int hill = ev.m_place >= TeamJumpFlag ? ev.m_place - TeamJumpFlag : ev.m_place;
        loadHill( hill );
        m_settings.m_hill = hill;
        startDrill( DrillE::TAKEOFF );
        return;
    }
    m_settings.m_discipline = ev.m_discipline;
    placeChoice() = ev.m_place;
    startSport( false, true );
}

void Game::careerDrillDone( bool done )
{
    careerTrained( m_careerData, done );
    careerSave();
    setCareerBoost( CareerBoostS() );
    m_settings.m_discipline = D_CAREER;
    m_inCompetition = false;
    m_drill = DrillE::NONE;
    m_pilot.reset();
    m_state = StateE::GAMES;
    m_careerScreen = 3;
    m_careerItem = 0;
    m_stateTime = 0.0f;
}

void Game::careerFinished( int place )
{
    setCareerBoost( CareerBoostS() );
    const int field = m_careerField > 1 ? m_careerField : 12;
    const bool jumped = m_gamesStage < static_cast<int>( m_careerCal.size() ) && m_careerCal[m_gamesStage].m_discipline == D_JUMP && m_careerJumps > 0;
    careerResult( m_careerData, place, field, jumped ? m_careerPerfectEnd : 0, jumped && m_careerPerfectAll );
    ++m_gamesStage;
    m_settings.count( "career_races" );
    if ( place == 1 ) m_settings.count( "career_wins" );
    careerLooksToSettings();
    if ( !m_careerData.m_last.m_goals.empty() )
    {
        m_settings.count( "career_goals", static_cast<float>( m_careerData.m_last.m_goals.size() ) );
        unlockAchievement( m_settings, "CAREER_GOAL" );
    }
    for ( const CareerRivalS &r : m_careerData.m_rivals )
        if ( r.m_beat >= 10 ) unlockAchievement( m_settings, "CAREER_DUEL" );
    careerSave();
    m_settings.m_discipline = D_CAREER;
    // The result first (the table, the headline, the duels), then the hub or the season's end.
    m_careerNext = careerSeasonOver( m_careerData ) ? 4 : 3;
    m_careerScreen = 6;
    m_careerItem = 0;
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
    if ( place == 1 ) m_audio.fanfare( true );
}

void Game::updateCareer( const InputS &in )
{
    if ( m_stateTime < 0.35f ) return;
    const bool altNow = in.m_alt && !m_careerAltWas;
    m_careerAltWas = in.m_alt;
    const bool demoNext = m_launch.m_demo && m_stateTime > 5.0f;
    switch ( m_careerScreen )
    {
    case 1:
    {
        // The slots: continue, or begin anew (a used slot asks before it is overwritten).
        if ( m_careerAsk )
        {
            if ( in.m_accept )
            {
                m_careerAsk = false;
                careerCreate( m_careerItem );
            }
            else if ( in.m_back || in.m_up || in.m_down ) m_careerAsk = false;
            return;
        }
        if ( in.m_up ) m_careerItem = ( m_careerItem + CareerSlots - 1 ) % CareerSlots;
        if ( in.m_down ) m_careerItem = ( m_careerItem + 1 ) % CareerSlots;
        if ( in.m_back )
        {
            m_careerScreen = 0;
            m_state = StateE::TITLE;
            m_stateTime = 0.0f;
            m_games = false;
            return;
        }
        const CareerS &c = m_careerSlots[m_careerItem];
        if ( in.m_accept || demoNext )
        {
            if ( !c.m_used )
                careerCreate( m_careerItem );
            else
            {
                m_careerSlot = m_careerItem;
                m_careerData = c;
                careerRun();
                m_careerScreen = m_careerData.m_retired ? 5 : careerSeasonOver( m_careerData ) ? 4 : 3;
            }
        }
        else if ( altNow && c.m_used )
            m_careerAsk = true;
        break;
    }
    case 2:
    {
        // Making the athlete. On the name's line the keyboard types (the letters also steer, so they are taken here
        // and nothing else moves meanwhile); the list of names is for the gamepad.
        std::string typed;
        for ( int ch = GetCharPressed(); ch != 0; ch = GetCharPressed() )
            if ( careerNameChar( ch ) ) typed += careerUtf8( ch );
        if ( m_createRow == 0 )
        {
            if ( !typed.empty() )
            {
                if ( !m_createTyped ) m_create.m_name.clear();
                m_createTyped = true;
                m_create.m_name = careerCleanName( m_create.m_name + typed );
                if ( typed.back() == ' ' && m_create.m_name.size() < 16 && !m_create.m_name.empty() && m_create.m_name.back() != ' ' ) m_create.m_name += ' ';
                return;
            }
            if ( IsKeyPressed( KEY_BACKSPACE ) || IsKeyPressedRepeat( KEY_BACKSPACE ) )
            {
                m_createTyped = true;
                std::string &n = m_create.m_name;
                while ( !n.empty() && ( static_cast<unsigned char>( n.back() ) & 0xC0 ) == 0x80 ) n.pop_back();   // a letter's trailing bytes
                if ( !n.empty() ) n.pop_back();
                return;
            }
        }
        const int rows = 9;
        if ( m_createRow == 0 && in.m_accept )
        {
            m_createRow = 1;   // the name is done (the letters and Space type, Enter goes on)
            return;
        }
        if ( in.m_back && !( m_createRow == 0 && IsKeyPressed( KEY_BACKSPACE ) ) )
        {
            m_careerScreen = 1;
            m_careerItem = m_careerSlot;
            return;
        }
        if ( in.m_up ) m_createRow = ( m_createRow + rows - 1 ) % rows;
        if ( in.m_down ) m_createRow = ( m_createRow + 1 ) % rows;
        const int dir = ( in.m_right ? 1 : 0 ) - ( in.m_left ? 1 : 0 ) + ( in.m_accept && m_createRow != 8 ? 1 : 0 );
        if ( m_createRow == 8 && ( in.m_accept || demoNext ) )
        {
            careerBeginNew();
            return;
        }
        if ( dir == 0 ) return;
        switch ( m_createRow )
        {
        case 0:
        {
            const std::vector<std::string> names = nameList( m_create.m_female );
            const int                      n = static_cast<int>( names.size() );
            m_createName = ( m_createName + n + dir ) % n;
            m_create.m_name = names[m_createName];
            m_createTyped = false;
            break;
        }
        case 1:
        {
            int at = 0;
            for ( int i = 0; i < nationCount(); ++i )
                if ( m_create.m_nation == nationAt( i ).m_code ) at = i;
            m_create.m_nation = nationAt( ( at + nationCount() + dir ) % nationCount() ).m_code;
            break;
        }
        case 2:
            m_create.m_female = !m_create.m_female;
            if ( !m_createTyped ) m_create.m_name = nameList( m_create.m_female )[m_createName % 24];
            break;
        case 3:
        {
            int d = m_create.m_look;
            for ( int k = 0; k < DesignCount; ++k )
            {
                d = ( d + DesignCount + dir ) % DesignCount;
                if ( careerLookOpen( m_create, d ) || designUnlocked( d ) ) break;
            }
            m_create.m_look = d;
            break;
        }
        case 4:
        {
            const int n = static_cast<int>( mainChoices().size() );
            m_createMain = ( m_createMain + n + dir ) % n;
            // A side sport is not the main one: it steps aside.
            for ( int k = 0; k < CareerMaxSides; ++k )
                if ( m_createSide[k] == m_createMain ) m_createSide[k] = 0;
            break;
        }
        case 5:
        case 6:
        {
            if ( m_createMain == 0 ) break;   // an all-rounder races everything
            const int n = static_cast<int>( mainChoices().size() ), k = m_createRow - 5;
            for ( int tries = 0; tries < n; ++tries )
            {
                m_createSide[k] = ( m_createSide[k] + n + dir ) % n;
                const bool taken = m_createSide[k] == m_createMain || ( m_createSide[k] > 0 && m_createSide[k] == m_createSide[1 - k] );
                if ( !taken ) break;
            }
            break;
        }
        case 7: m_create.m_difficulty = ( m_create.m_difficulty + DifficultyCount + dir ) % DifficultyCount; break;
        default: break;
        }
        break;
    }
    case 3:
    {
        // The hub: the next race, a training drill, the training focus, the look, the goals, away.
        const int items = 6;
        if ( in.m_up ) m_careerItem = ( m_careerItem + items - 1 ) % items;
        if ( in.m_down ) m_careerItem = ( m_careerItem + 1 ) % items;
        if ( in.m_back )
        {
            careerLeave();
            return;
        }
        if ( m_careerItem == 2 && ( in.m_left || in.m_right || in.m_accept ) )
        {
            // The focus: none, or a skill of the sports on the calendar (it grows a little with every race).
            std::vector<int> options = { -1 };
            for ( const CalEventS &e : m_careerCal )
            {
                const int k = skillOfDiscipline( e.m_discipline );
                if ( k >= 0 && std::find( options.begin(), options.end(), k ) == options.end() ) options.push_back( k );
            }
            const int dir = in.m_left ? -1 : 1;
            const int at = static_cast<int>( std::find( options.begin(), options.end(), m_careerData.m_focus ) - options.begin() );
            const int n = static_cast<int>( options.size() );
            m_careerData.m_focus = options[static_cast<size_t>( ( ( at >= n ? 0 : at ) + n + dir ) % n )];
            careerSave();
            return;
        }
        if ( m_careerItem == 3 && ( in.m_left || in.m_right ) )
        {
            const int dir = in.m_right ? 1 : -1;
            int       d = m_careerData.m_look;
            for ( int k = 0; k < DesignCount; ++k )
            {
                d = ( d + DesignCount + dir ) % DesignCount;
                if ( careerLookOpen( m_careerData, d ) || designUnlocked( d ) ) break;
            }
            m_careerData.m_look = d;
            m_settings.m_design = d;
            careerSave();
        }
        if ( !in.m_accept && !demoNext ) return;
        if ( m_careerItem == 0 || demoNext )
            careerStartEvent();
        else if ( m_careerItem == 1 )
            careerTrain();
        else if ( m_careerItem == 4 )
        {
            m_careerScreen = 7;
            m_careerPage = 0;
            m_stateTime = 0.0f;
        }
        else if ( m_careerItem == 5 )
            careerLeave();
        break;
    }
    case 4:
    {
        // The season is over: its standing; on to the next (the athlete may retire).
        if ( in.m_back )
        {
            careerLeave();
            return;
        }
        if ( !in.m_accept && !demoNext ) return;
        const int sponsorBefore = m_careerData.m_sponsor;
        const int cupsBefore = m_careerData.m_cups;
        const int seasonNow = m_careerData.m_season + 1, standing = careerStanding( m_careerData ), points = m_careerData.m_points;
        careerEndSeason( m_careerData );
        if ( !m_launch.m_demo ) steamScore( "career:season", m_careerData.m_bestSeasonPoints, false );
        m_careerNews.clear();
        if ( m_careerData.m_cups > cupsBefore )
        {
            m_careerNews.push_back( L( "Gesamtweltcup gewonnen!", "Overall World Cup won!" ) );
            m_settings.count( "season_wins" );
            unlockAchievement( m_settings, "CAREER_CUP" );
            m_audio.fanfare( true );
        }
        if ( m_careerData.m_sponsor > sponsorBefore )
            m_careerNews.push_back( std::string( L( "Neuer Sponsor: ", "New sponsor: " ) ) + sponsorName( m_careerData.m_sponsor ) );
        for ( int d = 2; d < 8; ++d )
            if ( careerLookOpen( m_careerData, d ) && !careerLookOpen( [&] { CareerS o = m_careerData; o.m_sponsor = sponsorBefore; o.m_cups = cupsBefore; return o; }(), d ) )
                m_careerNews.push_back( std::string( L( "Neue Ausr\xC3\xBC" "stung: ", "New look: " ) ) + L( design( d ).m_name, design( d ).m_nameEn ) );
        careerSave();
        std::vector<std::string> news = m_careerNews;
        careerRun();
        m_careerNews = news;
        m_careerScreen = m_careerData.m_retired ? 5 : 3;
        // The season's highlight reel (the best moments of what was run), then on.
        startReel( { std::string( L( "Karriere \xC2\xB7 Saison ", "Career \xC2\xB7 season " ) ) + std::to_string( seasonNow ),
                     std::string( L( "Weltcup Platz ", "World Cup place " ) ) + std::to_string( standing ),
                     std::to_string( points ) + L( " Punkte", " points" ) } );
        break;
    }
    case 5:
        if ( in.m_accept || in.m_back || demoNext )
        {
            if ( in.m_accept || demoNext )
                startReel( { std::string( L( "Karriere-Ende \xC2\xB7 ", "Retirement \xC2\xB7 " ) ) + m_careerData.m_name,
                             std::to_string( m_careerData.m_cups ) + L( " Gesamtweltcups", " overall World Cups" ),
                             std::to_string( m_careerData.m_medals[0] ) + "/" + std::to_string( m_careerData.m_medals[1] ) + "/" +
                                 std::to_string( m_careerData.m_medals[2] ) + L( " Medaillen", " medals" ) } );
            careerLeave();
        }
        break;
    case 6:
        // The event's result: on to the hub, or the season's end.
        if ( in.m_accept || in.m_back || demoNext )
        {
            m_careerScreen = m_careerNext;
            m_careerItem = 0;
            m_stateTime = 0.0f;
        }
        break;
    case 7:
        // Goals, rivals, skills and headlines: pages with left and right, back to the hub.
        if ( in.m_left || in.m_right ) m_careerPage = ( m_careerPage + 3 + ( in.m_right ? 1 : -1 ) ) % 3;
        if ( in.m_back || in.m_accept )
        {
            m_careerScreen = 3;
            m_careerItem = 4;
            m_stateTime = 0.0f;
        }
        break;
    default: break;
    }
}

void Game::drawCareerSeason( float a, bool compact )
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const CareerS &c = m_careerData;
    const float top = compact ? 140 : 112;
    const float px = w * 0.5f - 620 * s, py = top * s, pw = 640 * s, ph = h - py - ( compact ? 252 : 100 ) * s;
    m_ui.panel( { px, py, pw, ph }, fade( Panel, a ) );
    // The calendar: every race with its place and, in the cup, its points. A long season shows the stretch round the next race.
    const int          n = static_cast<int>( m_careerCal.size() );
    const int          maxRows = std::max( 6, static_cast<int>( ( ph - 20 * s ) / ( 27 * s ) ) );
    const int          rows = std::min( n, maxRows );
    const int          first = n > rows ? std::clamp( c.m_event - rows / 3, 0, n - rows ) : 0;
    const float        rowH = std::min( 38 * s, ( ph - 20 * s ) / static_cast<float>( std::max( rows, 1 ) ) );
    const float        fs = std::min( 22 * s, rowH * 0.66f );
    static const int   Points[] = { 100, 80, 60, 50, 45, 40, 36, 32, 29, 26, 24, 22, 20, 18, 16 };
    for ( int r = 0; r < rows; ++r )
    {
        const int        i = first + r;
        const CalEventS &ev = m_careerCal[i];
        const float      y = py + 10 * s + r * rowH;
        const bool       next = i == c.m_event && !careerSeasonOver( c );
        if ( next ) DrawRectangleRounded( { px + 8 * s, y - 2 * s, pw - 16 * s, rowH - 2 * s }, 0.2f, 4, fade( { 255, 196, 40, 50 }, a ) );
        m_ui.text( std::to_string( i + 1 ) + ".", px + 40 * s, y, fs, fade( next ? Accent : Dim, a ), AlignE::RIGHT );
        const bool special = ev.m_kind != CalKindE::CUP;
        const std::string nation = careerPlaceNation( ev.m_discipline, ev.m_place );
        const float       textW = pw - 54 * s - ( special ? 190.0f : 150.0f ) * s;
        std::string       line = std::string( disciplineName( ev.m_discipline ) ) + "  \xC2\xB7  " + placeOf( ev );
        float             size = fs;
        if ( m_ui.width( line, size ) > textW ) size = std::max( fs * 0.7f, fs * textW / m_ui.width( line, size ) );
        // A long place (a venue with its distance and the women's distance) that even the smaller size cannot fit is cut with dots.
        while ( line.size() > 8 && m_ui.width( line, size ) > textW )
        {
            while ( ( static_cast<unsigned char>( line.back() ) & 0xC0 ) == 0x80 ) line.pop_back();   // not inside a letter
            line.pop_back();
            if ( m_ui.width( line + "...", size ) <= textW ) line += "...";
        }
        m_ui.text( line, px + 54 * s, y + ( fs - size ) * 0.5f, size, fade( i <= c.m_event ? Ink : Dim, a ) );
        if ( !nation.empty() ) m_ui.text( nation, px + pw - 96 * s, y + fs * 0.12f, fs * 0.75f, fade( Dim, a ), AlignE::RIGHT );
        if ( special )
        {
            const float tw = m_ui.width( kindWord( ev.m_kind ), fs * 0.8f );
            m_ui.panel( { px + pw - 160 * s - tw - 10 * s, y + 1 * s, tw + 16 * s, fs * 1.05f }, fade( ev.m_kind == CalKindE::GAMES ? Color{ 200, 150, 30, 200 } : Color{ 60, 110, 190, 200 }, a ) );
            m_ui.text( kindWord( ev.m_kind ), px + pw - 160 * s - tw - 2 * s, y + fs * 0.09f, fs * 0.8f, fade( Ink, a ) );
        }
        if ( i < static_cast<int>( c.m_places.size() ) )
        {
            const int p = c.m_places[i];
            std::string text = p > 0 ? std::to_string( p ) + "." : std::string( "\xE2\x80\x93" );
            if ( ev.m_kind == CalKindE::CUP && p > 0 && p <= 15 ) text += "  +" + std::to_string( Points[p - 1] );
            m_ui.text( text, px + pw - 20 * s, y, fs, fade( p == 1 ? Accent : p > 0 && p <= 3 ? goodColor() : Ink, a ), AlignE::RIGHT );
        }
    }
    if ( first > 0 ) drawTri( px + pw - 22 * s, py - 10 * s, 6 * s, true, fade( Dim, a ) );
    if ( first + rows < n ) drawTri( px + pw - 22 * s, py + ph + 10 * s, 6 * s, false, fade( Dim, a ) );
}

void Game::drawCareer()
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float a = smooth01( m_stateTime / 0.35f );
    const CareerS &c = m_careerData;
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), fade( { 6, 10, 20, 170 }, a ) );
    const std::string act = actionKey(), back = backKey();
    auto flag = [&]( const std::string &code, float x, float y, float fw )
    {
        const Texture2D &t = flagTexture( code );
        DrawTexturePro( t, { 0, 0, static_cast<float>( t.width ), static_cast<float>( t.height ) }, { x, y, fw, fw * 2.0f / 3.0f }, { 0, 0 }, 0.0f, fade( WHITE, a ) );
    };
    // A text in lines of at most `width` pixels; returns where the next line would start.
    auto wrapped = [&]( const std::string &text, float x, float y, float width, float size, Color col )
    {
        for ( const std::string &line : wrapLines( m_ui, text, width, size ) )
        {
            m_ui.text( line, x, y, size, col );
            y += size * 1.3f;
        }
        return y;
    };
    // The standings: the first rows and the player's own.
    auto standings = [&]( float x, float y, float width, int rows, bool all )
    {
        struct RowS
        {
            std::string m_name, m_nation;
            int         m_points;
            bool        m_me;
        };
        std::vector<RowS> list;
        list.push_back( { c.m_name, c.m_nation, c.m_points, true } );
        for ( const CareerRivalS &r : c.m_rivals ) list.push_back( { r.m_name, r.m_nation, r.m_points, false } );
        std::stable_sort( list.begin(), list.end(), []( const RowS &p, const RowS &q ) { return p.m_points > q.m_points; } );
        int shown = 0;
        for ( int i = 0; i < static_cast<int>( list.size() ); ++i )
        {
            if ( !all && i >= rows && !list[i].m_me ) continue;
            if ( !all && i >= rows && shown >= rows ) y += 4 * s;
            const float ry = y + shown * 27 * s;
            const Color col = list[i].m_me ? Accent : Ink;
            if ( list[i].m_me ) DrawRectangleRounded( { x - 8 * s, ry - 3 * s, width + 16 * s, 28 * s }, 0.3f, 4, fade( { 255, 196, 40, 50 }, a ) );
            m_ui.text( std::to_string( i + 1 ) + ".", x + 30 * s, ry, 20 * s, fade( col, a ), AlignE::RIGHT );
            m_ui.text( list[i].m_name, x + 42 * s, ry, 20 * s, fade( col, a ) );
            m_ui.text( list[i].m_nation, x + width - 90 * s, ry + 3 * s, 16 * s, fade( Dim, a ) );
            m_ui.text( std::to_string( list[i].m_points ), x + width, ry, 20 * s, fade( col, a ), AlignE::RIGHT );
            ++shown;
        }
    };
    // The newspaper's strip: the latest headline of the career.
    auto ticker = [&]( float y )
    {
        if ( c.m_news.empty() ) return;
        const NewsS &n = c.m_news.back();
        DrawRectangleRounded( { 20 * s, y, w - 40 * s, 28 * s }, 0.3f, 4, fade( { 232, 224, 200, 235 }, a ) );
        m_ui.text( L( "SCHNEE-ANZEIGER", "SNOW BULLETIN" ), 32 * s, y + 6 * s, 14 * s, fade( { 120, 40, 30, 255 }, a ) );
        std::string text = careerHeadline( c, n );
        float       size = 20 * s;
        const float room = w - 40 * s - 200 * s;
        if ( m_ui.width( text, size ) > room ) size = std::max( 13 * s, size * room / m_ui.width( text, size ) );
        m_ui.text( text, 190 * s, y + 4 * s + ( 20 * s - size ) * 0.4f, size, fade( { 28, 24, 20, 255 }, a ) );
    };

    switch ( m_careerScreen )
    {
    case 1:
    {
        m_ui.text( L( "KARRIERE", "CAREER" ), w * 0.5f, 26 * s, 56 * s, fade( Ink, a ), AlignE::CENTER );
        m_ui.text( L( "Spielstand w\xC3\xA4hlen", "Choose a save slot" ), w * 0.5f, 92 * s, 26 * s, fade( Accent, a ), AlignE::CENTER );
        const float pw = 820 * s, rh = 124 * s, px = w * 0.5f - pw * 0.5f, py = 150 * s;
        for ( int i = 0; i < CareerSlots; ++i )
        {
            const CareerS &sl = m_careerSlots[i];
            const float    y = py + i * ( rh + 14 * s );
            m_ui.panel( { px, y, pw, rh }, fade( Panel, a ) );
            if ( i == m_careerItem ) DrawRectangleRoundedLines( { px, y, pw, rh }, 0.12f, 6, fade( Accent, a ) );
            m_ui.text( std::string( L( "Spielstand ", "Slot " ) ) + std::to_string( i + 1 ), px + 24 * s, y + 12 * s, 20 * s, fade( Dim, a ) );
            if ( !sl.m_used )
            {
                m_ui.text( L( "frei \xE2\x80\x93 eine neue Karriere beginnen", "empty \xE2\x80\x93 begin a new career" ), px + 24 * s, y + 52 * s, 28 * s,
                           fade( i == m_careerItem ? Ink : Dim, a ) );
                continue;
            }
            flag( sl.m_nation, px + 24 * s, y + 42 * s, 66 * s );
            m_ui.text( sl.m_name, px + 112 * s, y + 38 * s, 32 * s, fade( Ink, a ) );
            const std::string where = sl.m_retired ? std::string( L( "Karriere beendet", "Career ended" ) )
                                                   : std::string( L( "Saison ", "Season " ) ) + std::to_string( sl.m_season + 1 ) + "/" + std::to_string( CareerSeasons ) +
                                                         "  \xC2\xB7  " + L( "Weltcup Platz ", "World Cup place " ) + std::to_string( careerStanding( sl ) );
            m_ui.text( where, px + 112 * s, y + 78 * s, 22 * s, fade( Dim, a ) );
            m_ui.text( std::string( sl.m_main < 0 ? L( "Allrounder", "All-rounder" ) : disciplineName( sl.m_main ) ), px + pw - 24 * s, y + 14 * s, 22 * s, fade( Accent, a ), AlignE::RIGHT );
            m_ui.text( std::to_string( sl.m_cups ) + L( " Weltcups  \xC2\xB7  ", " cups  \xC2\xB7  " ) + std::to_string( sl.m_medals[0] ) + "/" + std::to_string( sl.m_medals[1] ) + "/" +
                           std::to_string( sl.m_medals[2] ) + L( " Medaillen", " medals" ),
                       px + pw - 24 * s, y + 52 * s, 20 * s, fade( Dim, a ), AlignE::RIGHT );
            m_ui.text( std::string( L( "Form: ", "Form: " ) ) + formWord( sl.m_form ), px + pw - 24 * s, y + 84 * s, 20 * s, fade( Dim, a ), AlignE::RIGHT );
        }
        if ( m_careerAsk )
        {
            DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), fade( { 0, 0, 0, 150 }, a ) );
            m_ui.panel( { w * 0.5f - 380 * s, h * 0.5f - 90 * s, 760 * s, 180 * s }, { 14, 24, 44, 245 } );
            m_ui.text( std::string( L( "Spielstand ", "Overwrite slot " ) ) + std::to_string( m_careerItem + 1 ) + L( " \xC3\xBC" "berschreiben?", "?" ), w * 0.5f, h * 0.5f - 72 * s, 32 * s,
                       Accent, AlignE::CENTER );
            m_ui.text( std::string( L( "Die Karriere von ", "The career of " ) ) + m_careerSlots[m_careerItem].m_name + L( " geht dabei verloren.", " is lost." ), w * 0.5f, h * 0.5f - 22 * s,
                       24 * s, Ink, AlignE::CENTER );
            m_ui.text( act + L( ": ja, \xC3\xBC" "berschreiben    ", ": yes, overwrite    " ) + back + L( ": abbrechen", ": cancel" ), w * 0.5f, h * 0.5f + 40 * s, 24 * s, Ink, AlignE::CENTER );
        }
        else
            m_ui.text( act + L( ": weiter / neu    ", ": continue / new    " ) + secondName( m_gamepad, m_settings ) + L( ": neu beginnen (\xC3\xBC" "berschreibt)    ", ": start over (overwrites)    " ) + back + L( ": zur\xC3\xBC" "ck", ": back" ),
                       w * 0.5f, h - 64 * s, 24 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    case 2:
    {
        m_ui.text( L( "NEUE KARRIERE", "NEW CAREER" ), w * 0.5f, 22 * s, 52 * s, fade( Ink, a ), AlignE::CENTER );
        m_ui.text( std::string( L( "Spielstand ", "Slot " ) ) + std::to_string( m_careerSlot + 1 ), w * 0.5f, 80 * s, 24 * s, fade( Accent, a ), AlignE::CENTER );
        const float px = w * 0.5f - 600 * s, py = 118 * s, pw = 760 * s, rh = 56 * s;
        m_ui.panel( { px, py, pw, 9 * rh + 20 * s }, fade( Panel, a ) );
        const std::vector<int> mains = mainChoices();
        auto                   sportAt = [&]( int at ) { return mains[static_cast<size_t>( std::clamp( at, 0, static_cast<int>( mains.size() ) - 1 ) )]; };
        const int              mainD = sportAt( m_createMain );
        const bool             blink = std::fmod( m_time, 1.0f ) < 0.5f;
        std::string            rows[9];
        rows[0] = std::string( L( "Name:  ", "Name:  " ) ) + ( m_createTyped ? m_create.m_name + ( blink ? "_" : " " ) : "\xE2\x80\xB9 " + m_create.m_name + " \xE2\x80\xBA" );
        rows[1] = std::string( L( "Nation:  ", "Nation:  " ) ) + "\xE2\x80\xB9 " + m_create.m_nation + " \xE2\x80\xBA";
        rows[2] = std::string( L( "K\xC3\xB6rper:  ", "Body:  " ) ) + ( m_create.m_female ? L( "Frau", "woman" ) : L( "Mann", "man" ) );
        rows[3] = std::string( L( "Ausr\xC3\xBC" "stung:  ", "Look:  " ) ) + "\xE2\x80\xB9 " + L( design( m_create.m_look ).m_name, design( m_create.m_look ).m_nameEn ) + " \xE2\x80\xBA";
        rows[4] = std::string( L( "Hauptsportart:  ", "Main sport:  " ) ) + "\xE2\x80\xB9 " + ( mainD < 0 ? L( "Allrounder (alle Sportarten)", "All-rounder (every sport)" ) : disciplineName( mainD ) ) + " \xE2\x80\xBA";
        for ( int k = 0; k < CareerMaxSides; ++k )
        {
            const int d = sportAt( m_createSide[k] );
            rows[5 + k] = std::string( L( "Nebensportart ", "Side sport " ) ) + std::to_string( k + 1 ) + ":  " +
                          ( mainD < 0 ? std::string( "\xE2\x80\x93" ) : "\xE2\x80\xB9 " + std::string( d < 0 ? L( "keine", "none" ) : disciplineName( d ) ) + " \xE2\x80\xBA" );
        }
        rows[7] = std::string( L( "Schwierigkeit:  ", "Difficulty:  " ) ) + diffName( m_create.m_difficulty );
        rows[8] = L( "Karriere beginnen", "Begin the career" );
        for ( int i = 0; i < 9; ++i )
        {
            const float y = py + 10 * s + i * rh;
            if ( i == m_createRow ) DrawRectangleRounded( { px + 8 * s, y, pw - 16 * s, rh - 6 * s }, 0.25f, 4, fade( { 255, 196, 40, 60 }, a ) );
            const bool  off = mainD < 0 && ( i == 5 || i == 6 );
            m_ui.text( rows[i], px + 28 * s, y + 8 * s, 28 * s, fade( i == m_createRow ? Ink : Dim, a * ( off ? 0.5f : 1.0f ) ) );
        }
        // The athlete as he stands: flag, suit colours, what the main sport means.
        const float rx = px + pw + 30 * s, rw = 440 * s;
        m_ui.panel( { rx, py, rw, 9 * rh + 20 * s }, fade( Panel, a ) );
        flag( m_create.m_nation, rx + rw * 0.5f - 90 * s, py + 24 * s, 180 * s );
        m_ui.text( m_create.m_name.empty() ? std::string( "?" ) : m_create.m_name, rx + rw * 0.5f, py + 160 * s, 34 * s, fade( Ink, a ), AlignE::CENTER );
        const DesignS &d = design( m_create.m_look );
        const Color    sw[3] = { d.m_suitA, d.m_suitB, d.m_suitC };
        for ( int k = 0; k < 3; ++k ) DrawRectangleRounded( { rx + rw * 0.5f - 96 * s + k * 68 * s, py + 214 * s, 60 * s, 60 * s }, 0.3f, 4, fade( sw[k], a ) );
        float ty = py + 296 * s;
        ty = wrapped( mainD < 0 ? L( "Jede Saison zw\xC3\xB6lf von zwanzig Sportarten und zwei Team-Formate; bei WM und Spielen starten mehrere.", "Every season twelve of the twenty sports and two team formats; several start at worlds and games." )
                                : L( "Deine Sportart sechsmal, jede Nebensportart zweimal, dazu zwei Gastrennen; je ein Start bei WM und Spielen.", "Your sport six times, each side sport twice, two guest races; a start each at worlds and games." ),
                      rx + 24 * s, ty, rw - 48 * s, 18 * s, fade( Dim, a ) );
        ty = wrapped( L( "Die Saison reist von Land zu Land. Rivalen, Schlagzeilen und Sponsorenziele begleiten dich. Tippen: Name eingeben, \xE2\x80\xB9 \xE2\x80\xBA: aus der Liste.",
                         "The season travels from country to country. Rivals, headlines and sponsor goals come with you. Type to enter a name, \xE2\x80\xB9 \xE2\x80\xBA: from the list." ),
                      rx + 24 * s, ty + 8 * s, rw - 48 * s, 18 * s, fade( Dim, a ) );
        m_ui.text( back + L( ": zur\xC3\xBC" "ck    ", ": back    " ) + act + L( ": weiter / \xC3\xA4ndern", ": next / change" ), w * 0.5f, h - 56 * s, 24 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    case 3:
    {
        m_ui.text( std::string( L( "KARRIERE  \xC2\xB7  Saison ", "CAREER  \xC2\xB7  Season " ) ) + std::to_string( c.m_season + 1 ) + "/" + std::to_string( CareerSeasons ), w * 0.5f, 14 * s, 42 * s,
                   fade( Ink, a ), AlignE::CENTER );
        std::string sports = c.m_main < 0 ? std::string( L( "Allrounder", "All-rounder" ) ) : std::string( disciplineName( c.m_main ) );
        for ( int sd : c.m_sides ) sports += std::string( " + " ) + disciplineName( sd );
        m_ui.text( c.m_name + "  (" + c.m_nation + ")  \xC2\xB7  " + sports, w * 0.5f, 62 * s, 22 * s, fade( Accent, a ), AlignE::CENTER );
        ticker( 98 * s );
        drawCareerSeason( a, true );
        // The right column: form, skills, sponsor, standing.
        const float mx = w * 0.5f + 40 * s, py = 140 * s, mw = 580 * s, ph = h - py - 252 * s;
        m_ui.panel( { mx, py, mw, ph }, fade( Panel, a ) );
        float y = py + 10 * s;
        flag( c.m_nation, mx + 20 * s, y + 2 * s, 54 * s );
        m_ui.text( std::string( L( "Form: ", "Form: " ) ) + formWord( c.m_form ), mx + 90 * s, y, 24 * s, fade( Ink, a ) );
        bar( mx + 270 * s, y + 8 * s, mw - 292 * s, 16 * s, c.m_form, c.m_form < 0.35f ? badColor() : c.m_form < 0.65f ? warnColor() : goodColor() );
        y += 40 * s;
        for ( int k : careerSkillsShown( c ) )
        {
            const int   lv = skillLevel( c, k );
            const float into = lv >= SkillMaxLevel ? 1.0f : static_cast<float>( c.m_xp[k] % SkillXpPerLevel ) / static_cast<float>( SkillXpPerLevel );
            m_ui.text( skillName( k ), mx + 24 * s, y, 19 * s, fade( Ink, a ) );
            if ( k == c.m_focus ) drawDiamond( mx + 34 * s + m_ui.width( skillName( k ), 19 * s ), y + 11 * s, 5 * s, fade( Accent, a ) );
            m_ui.text( std::string( "Lv " ) + std::to_string( lv ), mx + 200 * s, y, 19 * s, fade( Accent, a ) );
            bar( mx + 270 * s, y + 5 * s, mw - 292 * s, 11 * s, into, fade( { 120, 180, 255, 255 }, a ) );
            y += 25 * s;
        }
        m_ui.text( std::string( L( "Sponsor: ", "Sponsor: " ) ) + sponsorName( c.m_sponsor ) + ( sponsorNextAt( c ) > 0 ? "  (" + std::to_string( c.m_total ) + "/" + std::to_string( sponsorNextAt( c ) ) + ")" : std::string() ), mx + 24 * s, y,
                   17 * s, fade( Dim, a ) );
        y += 23 * s;
        m_ui.text( std::string( L( "Rangliste: Platz ", "Ranking: place " ) ) + std::to_string( careerRanking( c ) ) + "   \xC2\xB7   " + std::to_string( c.m_cups ) + L( " Weltcups", " cups" ) + "   \xC2\xB7   " +
                       std::to_string( c.m_medals[0] ) + "/" + std::to_string( c.m_medals[1] ) + "/" + std::to_string( c.m_medals[2] ),
                   mx + 24 * s, y, 17 * s, fade( Dim, a ) );
        y += 28 * s;
        m_ui.text( L( "Weltcup-Wertung", "World Cup standing" ), mx + 24 * s, y, 21 * s, fade( Ink, a ) );
        y += 30 * s;
        standings( mx + 24 * s, y, mw - 48 * s, std::max( 3, static_cast<int>( ( py + ph - y - 30 * s ) / ( 27 * s ) ) - 1 ), false );
        // The menu.
        const float my = h - 240 * s, mw2 = 760 * s, mx2 = w * 0.5f - mw2 * 0.5f;
        m_ui.panel( { mx2, my, mw2, 196 * s }, fade( Panel, a ) );
        std::string drill;
        const bool  canTrain = careerDrillOf( &drill );
        std::string ev = m_gamesStage < static_cast<int>( m_careerCal.size() ) ? std::string( disciplineName( m_careerCal[m_gamesStage].m_discipline ) ) + "  \xC2\xB7  " + placeOf( m_careerCal[m_gamesStage] ) : "";
        const std::string items[6] = {
            std::string( L( "Weiter: ", "Next: " ) ) + ev,
            canTrain ? std::string( L( "Training: ", "Training: " ) ) + drill + L( "  (hebt die Form)", "  (lifts the form)" )
                     : std::string( L( "Training: f\xC3\xBCr diese Disziplin gibt es keins", "Training: none for this discipline" ) ),
            std::string( L( "Schwerpunkt:  \xE2\x80\xB9 ", "Focus:  \xE2\x80\xB9 " ) ) + ( c.m_focus >= 0 ? skillName( c.m_focus ) : L( "keiner", "none" ) ) + " \xE2\x80\xBA" +
                L( "   (w\xC3\xA4" "chst mit jedem Rennen)", "   (grows with every race)" ),
            std::string( L( "Ausr\xC3\xBC" "stung:  \xE2\x80\xB9 ", "Look:  \xE2\x80\xB9 " ) ) + L( design( c.m_look ).m_name, design( c.m_look ).m_nameEn ) + " \xE2\x80\xBA",
            std::string( L( "Ziele, Rivalen, Fertigkeiten", "Goals, rivals, skills" ) ),
            std::string( L( "Speichern und zum Men\xC3\xBC", "Save and back to the menu" ) ) };
        for ( int i = 0; i < 6; ++i )
        {
            const float yy = my + 8 * s + i * 30 * s;
            if ( i == m_careerItem ) DrawRectangleRounded( { mx2 + 8 * s, yy - 2 * s, mw2 - 16 * s, 29 * s }, 0.25f, 4, fade( { 255, 196, 40, 60 }, a ) );
            float size = 22 * s;
            if ( m_ui.width( items[i], size ) > mw2 - 48 * s ) size = size * ( mw2 - 48 * s ) / m_ui.width( items[i], size );
            m_ui.text( items[i], mx2 + 24 * s, yy + ( 22 * s - size ) * 0.5f, size, fade( i == 1 && !canTrain ? Dim : i == m_careerItem ? Ink : Dim, a ) );
        }
        float ny = my - 4 * s;
        for ( const std::string &line : m_careerNews )
        {
            m_ui.text( line, w * 0.5f, ny - 22 * s, 20 * s, fade( Accent, a ), AlignE::CENTER );
            ny -= 24 * s;
        }
        m_ui.text( act + L( ": w\xC3\xA4hlen    Pfeile: Eintrag    ", ": choose    arrows: entry    " ) + back + L( ": speichern und zur\xC3\xBC" "ck", ": save and back" ), w * 0.5f, h - 28 * s, 18 * s, fade( Dim, a ),
                   AlignE::CENTER );
        break;
    }
    case 4:
    {
        const int place = careerStanding( c );
        m_ui.text( std::string( L( "SAISON ", "SEASON " ) ) + std::to_string( c.m_season + 1 ) + L( " BEENDET", " OVER" ), w * 0.5f, 22 * s, 52 * s, fade( Ink, a ), AlignE::CENTER );
        m_ui.text( place == 1 ? L( "Gesamtweltcup gewonnen!", "Overall World Cup won!" )
                              : ( std::string( L( "Weltcup-Wertung: Platz ", "World Cup standing: place " ) ) + std::to_string( place ) ).c_str(),
                   w * 0.5f, 84 * s, 28 * s, fade( Accent, a ), AlignE::CENTER );
        drawCareerSeason( a, false );
        const float mx = w * 0.5f + 40 * s, py = 112 * s, mw = 580 * s, ph = h - py - 100 * s;
        m_ui.panel( { mx, py, mw, ph }, fade( Panel, a ) );
        m_ui.text( L( "Gesamtwertung", "Overall standing" ), mx + 24 * s, py + 12 * s, 26 * s, fade( Ink, a ) );
        standings( mx + 24 * s, py + 54 * s, mw - 48 * s, 11, true );
        const int medals = c.m_medals[0] + c.m_medals[1] + c.m_medals[2];
        m_ui.text( std::to_string( c.m_points ) + L( " Weltcup-Punkte  \xC2\xB7  Medaillen bisher ", " World Cup points  \xC2\xB7  medals so far " ) + std::to_string( medals ), mx + 24 * s, py + ph - 36 * s, 20 * s, fade( Dim, a ) );
        m_ui.text( act + ( c.m_season + 1 >= CareerSeasons ? L( ": die Karriere beenden", ": end the career" ) : L( ": in die n\xC3\xA4" "chste Saison", ": on to the next season" ) ) + "    " + back + L( ": speichern und zur\xC3\xBC" "ck", ": save and back" ),
                   w * 0.5f, h - 64 * s, 26 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    case 5:
    {
        // The career's end: every season, and what it all came to.
        m_ui.text( L( "KARRIERE-ENDE", "RETIREMENT" ), w * 0.5f, 20 * s, 52 * s, fade( Ink, a ), AlignE::CENTER );
        m_ui.text( c.m_name + "  (" + c.m_nation + ")  \xC2\xB7  " + std::to_string( CareerSeasons ) + L( " Saisons", " seasons" ), w * 0.5f, 80 * s, 26 * s, fade( Accent, a ), AlignE::CENTER );
        const float px = w * 0.5f - 620 * s, py = 124 * s, pw = 700 * s, ph = h - py - 100 * s;
        m_ui.panel( { px, py, pw, ph }, fade( Panel, a ) );
        const float rh = std::min( 40 * s, ( ph - 70 * s ) / 11.0f );
        m_ui.text( L( "Saison", "Season" ), px + 24 * s, py + 12 * s, 18 * s, fade( Dim, a ) );
        m_ui.text( L( "Platz", "Place" ), px + 190 * s, py + 12 * s, 18 * s, fade( Dim, a ), AlignE::RIGHT );
        m_ui.text( L( "Punkte", "Points" ), px + 320 * s, py + 12 * s, 18 * s, fade( Dim, a ), AlignE::RIGHT );
        m_ui.text( L( "Siege", "Wins" ), px + 430 * s, py + 12 * s, 18 * s, fade( Dim, a ), AlignE::RIGHT );
        m_ui.text( L( "Medaillen (G/S/B)", "Medals (G/S/B)" ), px + pw - 24 * s, py + 12 * s, 18 * s, fade( Dim, a ), AlignE::RIGHT );
        for ( size_t i = 0; i < c.m_history.size(); ++i )
        {
            const CareerSeasonS &h2 = c.m_history[i];
            const float          y = py + 46 * s + static_cast<float>( i ) * rh;
            const Color          col = h2.m_place == 1 ? Accent : Ink;
            m_ui.text( std::to_string( h2.m_year ), px + 24 * s, y, 22 * s, fade( col, a ) );
            m_ui.text( std::to_string( h2.m_place ) + ".", px + 190 * s, y, 22 * s, fade( col, a ), AlignE::RIGHT );
            m_ui.text( std::to_string( h2.m_points ), px + 320 * s, y, 22 * s, fade( col, a ), AlignE::RIGHT );
            m_ui.text( std::to_string( h2.m_wins ), px + 430 * s, y, 22 * s, fade( col, a ), AlignE::RIGHT );
            m_ui.text( std::to_string( h2.m_medals[0] ) + " / " + std::to_string( h2.m_medals[1] ) + " / " + std::to_string( h2.m_medals[2] ), px + pw - 24 * s, y, 22 * s, fade( col, a ), AlignE::RIGHT );
        }
        const float mx = px + pw + 24 * s, mw = 516 * s;
        m_ui.panel( { mx, py, mw, ph }, fade( Panel, a ) );
        m_ui.text( L( "Bilanz", "Career totals" ), mx + 24 * s, py + 12 * s, 28 * s, fade( Ink, a ) );
        struct LineS
        {
            std::string m_what, m_value;
        };
        const LineS lines[] = {
            { L( "Gesamtweltcups", "Overall World Cups" ), std::to_string( c.m_cups ) },
            { L( "Medaillen WM und Spiele (G/S/B)", "Worlds and games medals (G/S/B)" ), std::to_string( c.m_medals[0] ) + " / " + std::to_string( c.m_medals[1] ) + " / " + std::to_string( c.m_medals[2] ) },
            { L( "Rennen / Siege / Podien", "Races / wins / podiums" ), std::to_string( c.m_starts ) + " / " + std::to_string( c.m_wins ) + " / " + std::to_string( c.m_podiums ) },
            { L( "Weltcup-Punkte insgesamt", "World Cup points in all" ), std::to_string( c.m_total ) },
            { L( "Rekord: Punkte einer Saison", "Record: points in a season" ), std::to_string( c.m_bestSeasonPoints ) },
            { L( "Rekord: Podien in Folge", "Record: podiums in a row" ), std::to_string( c.m_bestStreak ) },
            { L( "Sponsorenziele erreicht", "Sponsor goals reached" ), std::to_string( c.m_goalsDone ) },
            { L( "Rangliste am Ende", "Final ranking" ), std::string( L( "Platz ", "place " ) ) + std::to_string( careerRanking( c ) ) },
            { L( "Sponsor", "Sponsor" ), sponsorName( c.m_sponsor ) } };
        float y = py + 56 * s;
        for ( const LineS &l : lines )
        {
            m_ui.text( l.m_what, mx + 24 * s, y, 19 * s, fade( Dim, a ) );
            m_ui.text( l.m_value, mx + mw - 24 * s, y, 21 * s, fade( Ink, a ), AlignE::RIGHT );
            y += 34 * s;
        }
        y += 6 * s;
        for ( int k = 0; k < SK_COUNT; k += 2 )
        {
            m_ui.text( std::string( skillName( k ) ) + "  Lv " + std::to_string( skillLevel( c, k ) ), mx + 24 * s, y, 18 * s, fade( Accent, a ) );
            m_ui.text( std::string( skillName( k + 1 ) ) + "  Lv " + std::to_string( skillLevel( c, k + 1 ) ), mx + mw * 0.5f + 8 * s, y, 18 * s, fade( Accent, a ) );
            y += 24 * s;
        }
        m_ui.text( act + L( ": zum Men\xC3\xBC", ": to the menu" ), w * 0.5f, h - 64 * s, 26 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    case 6:
    {
        // The result of the event: the headline, the table with the rivals marked, the duels, the goals.
        const CareerLastS &last = c.m_last;
        const int          idx = std::clamp( last.m_event, 0, std::max( 0, static_cast<int>( m_careerCal.size() ) - 1 ) );
        const CalEventS    ev = m_careerCal.empty() ? CalEventS() : m_careerCal[static_cast<size_t>( idx )];
        m_ui.text( std::string( L( "ERGEBNIS  \xC2\xB7  ", "RESULT  \xC2\xB7  " ) ) + disciplineName( ev.m_discipline ), w * 0.5f, 14 * s, 40 * s, fade( Ink, a ), AlignE::CENTER );
        const std::string nation = careerPlaceNation( ev.m_discipline, ev.m_place );
        m_ui.text( placeOf( ev ) + ( nation.empty() ? "" : "  (" + nation + ")" ) + ( ev.m_kind != CalKindE::CUP ? std::string( "  \xC2\xB7  " ) + kindWord( ev.m_kind ) : std::string() ), w * 0.5f, 60 * s, 22 * s,
                   fade( Accent, a ), AlignE::CENTER );
        // The newspaper: its masthead and the headline in two lines at most.
        const float bx = 20 * s, by = 96 * s, bw = w - 40 * s, bh = 78 * s;
        DrawRectangleRounded( { bx, by, bw, bh }, 0.08f, 4, fade( { 232, 224, 200, 240 }, a ) );
        m_ui.text( std::string( L( "DER SCHNEE-ANZEIGER", "THE SNOW BULLETIN" ) ) + "  \xC2\xB7  " + L( "Saison ", "Season " ) + std::to_string( c.m_season + 1 ), bx + 14 * s, by + 6 * s, 14 * s,
                   fade( { 120, 40, 30, 255 }, a ) );
        const std::string headline = careerHeadline( c, last.m_news );
        float             hs = 30 * s;
        std::vector<std::string> hl = wrapLines( m_ui, headline, bw - 40 * s, hs );
        while ( hl.size() > 2 && hs > 18 * s )
        {
            hs -= 2 * s;
            hl = wrapLines( m_ui, headline, bw - 40 * s, hs );
        }
        for ( size_t i = 0; i < hl.size() && i < 2; ++i ) m_ui.text( hl[i], bx + 20 * s, by + 24 * s + static_cast<float>( i ) * hs * 1.1f, hs, fade( { 28, 24, 20, 255 }, a ) );
        // The table.
        const float tx = 20 * s, ty = 188 * s, tw = 700 * s, th = h - ty - 84 * s;
        m_ui.panel( { tx, ty, tw, th }, fade( Panel, a ) );
        m_ui.text( L( "Platz", "Place" ), tx + 56 * s, ty + 8 * s, 16 * s, fade( Dim, a ), AlignE::RIGHT );
        m_ui.text( L( "Name", "Name" ), tx + 86 * s, ty + 8 * s, 16 * s, fade( Dim, a ) );
        if ( ev.m_kind == CalKindE::CUP ) m_ui.text( L( "Weltcup-Punkte", "World Cup points" ), tx + tw - 20 * s, ty + 8 * s, 16 * s, fade( Dim, a ), AlignE::RIGHT );
        const float rh = std::min( 33 * s, ( th - 44 * s ) / 11.5f );
        float       ry = ty + 34 * s;
        for ( const ResultRowS &r : last.m_rows )
        {
            const Color col = r.m_me ? Accent : r.m_rival >= 0 ? Ink : Dim;
            // A gap before the player's own line when he is beyond the first ten.
            const bool far = r.m_me && ( r.m_place > 10 || r.m_place == 0 );
            if ( far ) ry += 8 * s;
            if ( r.m_me ) DrawRectangleRounded( { tx + 8 * s, ry - 3 * s, tw - 16 * s, rh - 1 * s }, 0.25f, 4, fade( { 255, 196, 40, 55 }, a ) );
            m_ui.text( r.m_place > 0 ? std::to_string( r.m_place ) + "." : std::string( "\xE2\x80\x93" ), tx + 56 * s, ry, 20 * s, fade( col, a ), AlignE::RIGHT );
            if ( r.m_rival >= 0 ) DrawCircleV( { tx + 70 * s, ry + 10 * s }, 4 * s, fade( Accent, a ) );
            m_ui.text( r.m_name + ( r.m_me ? L( "  (du)", "  (you)" ) : "" ), tx + 86 * s, ry, 20 * s, fade( col, a ) );
            m_ui.text( r.m_nation, tx + tw - 160 * s, ry + 3 * s, 16 * s, fade( Dim, a ) );
            if ( ev.m_kind == CalKindE::CUP && r.m_points > 0 ) m_ui.text( "+" + std::to_string( r.m_points ), tx + tw - 20 * s, ry, 20 * s, fade( col, a ), AlignE::RIGHT );
            ry += rh;
        }
        DrawCircleV( { tx + 26 * s, ty + th - 18 * s }, 4 * s, fade( Accent, a ) );
        m_ui.text( L( "= Rivale", "= rival" ), tx + 38 * s, ty + th - 26 * s, 15 * s, fade( Accent, a ) );
        // The duels and the goals.
        const float rx = tx + tw + 20 * s, rw = w - rx - 20 * s;
        m_ui.panel( { rx, ty, rw, th }, fade( Panel, a ) );
        float y = ty + 10 * s;
        m_ui.text( L( "Duelle dieser Sportart", "Duels of this sport" ), rx + 20 * s, y, 21 * s, fade( Ink, a ) );
        y += 30 * s;
        for ( int r : last.m_duels )
        {
            const CareerRivalS &rv = c.m_rivals[static_cast<size_t>( r )];
            int                 rp = 0;
            for ( const ResultRowS &row : last.m_rows )
                if ( row.m_rival == r ) rp = row.m_place;
            const bool ahead = last.m_place > 0 && ( rp == 0 || last.m_place < rp );
            m_ui.text( rv.m_name, rx + 20 * s, y, 19 * s, fade( Ink, a ) );
            m_ui.text( rv.m_nation, rx + 20 * s + 210 * s, y + 3 * s, 15 * s, fade( Dim, a ) );
            m_ui.text( std::to_string( rv.m_beat ) + " : " + std::to_string( rv.m_lost ), rx + rw - 90 * s, y, 19 * s, fade( rv.m_beat >= rv.m_lost ? goodColor() : badColor(), a ), AlignE::RIGHT );
            drawTri( rx + rw - 40 * s, y + 12 * s, 6 * s, ahead, fade( ahead ? goodColor() : badColor(), a ) );
            y += 27 * s;
        }
        y += 6 * s;
        m_ui.text( L( "Sponsorenziele", "Sponsor goals" ), rx + 20 * s, y, 21 * s, fade( Ink, a ) );
        y += 30 * s;
        for ( size_t gi = 0; gi < c.m_goals.size(); ++gi )
        {
            const GoalS &g = c.m_goals[gi];
            const bool   now = std::find( last.m_goals.begin(), last.m_goals.end(), static_cast<int>( gi ) ) != last.m_goals.end();
            const Color  col = now ? Accent : g.m_done ? goodColor() : Ink;
            const std::string text = careerGoalText( c, g );
            float size = 17 * s;
            if ( m_ui.width( text, size ) > rw - 170 * s ) size = size * ( rw - 170 * s ) / m_ui.width( text, size );
            if ( g.m_done ) drawTick( rx + 20 * s, y, 17 * s, fade( col, a ) ); else DrawCircleV( { rx + 27 * s, y + 9 * s }, 3 * s, fade( col, a ) );
            m_ui.text( text, rx + 44 * s, y + ( 17 * s - size ) * 0.5f, size, fade( col, a ) );
            m_ui.text( careerGoalProgress( c, g ), rx + rw - 20 * s, y, 17 * s, fade( col, a ), AlignE::RIGHT );
            y += 26 * s;
        }
        if ( last.m_look >= 0 )
        {
            y += 4 * s;
            m_ui.text( std::string( L( "Neu: Ausr\xC3\xBC" "stung \xE2\x80\x9E", "New look \xE2\x80\x9C" ) ) + L( design( last.m_look ).m_name, design( last.m_look ).m_nameEn ) + L( "\xE2\x80\x9C", "\xE2\x80\x9D" ), rx + 20 * s, y, 19 * s,
                       fade( Accent, a ) );
            y += 26 * s;
        }
        y = std::max( y, ty + th - 40 * s );
        m_ui.text( std::string( L( "Weltcup: Platz ", "World Cup: place " ) ) + std::to_string( careerStanding( c ) ) + "  \xC2\xB7  " + std::to_string( c.m_points ) + L( " Punkte", " points" ), rx + 20 * s, y, 19 * s,
                   fade( Dim, a ) );
        m_ui.text( act + L( ": weiter", ": continue" ), w * 0.5f, h - 56 * s, 26 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    case 7:
    {
        // Goals, rivals, skills and headlines in three pages.
        m_ui.text( L( "ZIELE UND RIVALEN", "GOALS AND RIVALS" ), w * 0.5f, 18 * s, 46 * s, fade( Ink, a ), AlignE::CENTER );
        const char *pageName[3] = { L( "Sponsorenziele  \xC2\xB7  Schlagzeilen", "Sponsor goals  \xC2\xB7  headlines" ), L( "Rivalen und Bilanz", "Rivals and head-to-head" ),
                                    L( "Fertigkeiten", "Skills" ) };
        m_ui.text( std::string( "\xE2\x80\xB9 " ) + pageName[m_careerPage] + " \xE2\x80\xBA   " + std::to_string( m_careerPage + 1 ) + "/3", w * 0.5f, 70 * s, 24 * s, fade( Accent, a ), AlignE::CENTER );
        const float px = 40 * s, py = 112 * s, pw = w - 80 * s, ph = h - py - 90 * s;
        m_ui.panel( { px, py, pw, ph }, fade( Panel, a ) );
        float y = py + 16 * s;
        if ( m_careerPage == 0 )
        {
            m_ui.text( std::string( L( "Ziele dieser Saison", "This season's goals" ) ) + "  (" + std::to_string( c.m_goalsDone ) + L( " erreicht insgesamt)", " reached in all)" ), px + 24 * s, y, 24 * s, fade( Ink, a ) );
            y += 40 * s;
            for ( const GoalS &g : c.m_goals )
            {
                if ( g.m_done ) drawTick( px + 24 * s, y, 22 * s, fade( goodColor(), a ) ); else DrawCircleV( { px + 34 * s, y + 12 * s }, 4 * s, fade( Ink, a ) );
                m_ui.text( careerGoalText( c, g ), px + 54 * s, y, 22 * s, fade( g.m_done ? goodColor() : Ink, a ) );
                m_ui.text( careerGoalProgress( c, g ), px + pw - 24 * s, y, 22 * s, fade( g.m_done ? goodColor() : Dim, a ), AlignE::RIGHT );
                y += 34 * s;
            }
            y += 8 * s;
            std::string rewards;
            for ( int k = 0; k < 4; ++k )
                rewards += std::string( k ? "   \xC2\xB7   " : "" ) + L( design( 8 + k ).m_name, design( 8 + k ).m_nameEn ) + ( ( c.m_goalLooks & ( 1 << k ) ) ? L( " (erreicht)", " (earned)" ) : "" );
            m_ui.text( std::string( L( "Belohnung f\xC3\xBCr die ersten vier Ziele: Anzug und Brett  \xE2\x80\x93  ", "Reward for the first four goals: suit and board  \xE2\x80\x93  " ) ) + rewards, px + 24 * s, y, 18 * s, fade( Dim, a ) );
            y += 40 * s;
            m_ui.text( L( "Die letzten Schlagzeilen", "The latest headlines" ), px + 24 * s, y, 24 * s, fade( Ink, a ) );
            y += 36 * s;
            for ( size_t i = c.m_news.size(); i-- > 0 && y < py + ph - 30 * s; )
            {
                const std::string text = careerHeadline( c, c.m_news[i] );
                float             size = 18 * s;
                if ( m_ui.width( text, size ) > pw - 60 * s ) size = size * ( pw - 60 * s ) / m_ui.width( text, size );
                DrawCircleV( { px + 30 * s, y + 10 * s }, 3 * s, fade( i + 1 == c.m_news.size() ? Ink : Dim, a ) );
                m_ui.text( text, px + 44 * s, y, size, fade( i + 1 == c.m_news.size() ? Ink : Dim, a ) );
                y += 28 * s;
            }
        }
        else if ( m_careerPage == 1 )
        {
            m_ui.text( L( "Die zehn Rivalen: Bilanz gegen dich (du vor ihm : er vor dir)", "The ten rivals: the record against you (you ahead : him ahead)" ), px + 24 * s, y, 22 * s, fade( Ink, a ) );
            y += 40 * s;
            std::vector<int> order;
            for ( size_t i = 0; i < c.m_rivals.size(); ++i ) order.push_back( static_cast<int>( i ) );
            std::stable_sort( order.begin(), order.end(), [&]( int p, int q ) { return c.m_rivals[static_cast<size_t>( p )].m_points > c.m_rivals[static_cast<size_t>( q )].m_points; } );
            const float rowH = std::min( 38 * s, ( ph - 70 * s ) / 10.0f );
            for ( int r : order )
            {
                const CareerRivalS &rv = c.m_rivals[static_cast<size_t>( r )];
                m_ui.text( rv.m_name, px + 24 * s, y, 21 * s, fade( Ink, a ) );
                m_ui.text( rv.m_nation, px + 300 * s, y + 3 * s, 16 * s, fade( Dim, a ) );
                m_ui.text( std::to_string( rv.m_points ) + L( " Punkte", " pts" ), px + 440 * s, y, 19 * s, fade( Dim, a ), AlignE::RIGHT );
                const int   total = std::max( rv.m_beat + rv.m_lost, 1 );
                const float bx = px + 480 * s, bwid = pw - 480 * s - 150 * s;
                DrawRectangleRounded( { bx, y + 6 * s, bwid, 14 * s }, 0.5f, 4, fade( { 200, 70, 60, 200 }, a ) );
                DrawRectangleRounded( { bx, y + 6 * s, std::max( 6 * s, bwid * static_cast<float>( rv.m_beat ) / static_cast<float>( total ) ), 14 * s }, 0.5f, 4, fade( { 70, 190, 110, 230 }, a ) );
                m_ui.text( std::to_string( rv.m_beat ) + " : " + std::to_string( rv.m_lost ), px + pw - 24 * s, y, 21 * s, fade( rv.m_beat >= rv.m_lost ? goodColor() : badColor(), a ), AlignE::RIGHT );
                y += rowH;
            }
        }
        else
        {
            for ( int k = 0; k < SK_COUNT; ++k )
            {
                const int   lv = skillLevel( c, k );
                const float into = lv >= SkillMaxLevel ? 1.0f : static_cast<float>( c.m_xp[k] % SkillXpPerLevel ) / static_cast<float>( SkillXpPerLevel );
                m_ui.text( skillName( k ), px + 24 * s, y, 22 * s, fade( Ink, a ) );
                if ( k == c.m_focus ) drawDiamond( px + 38 * s + m_ui.width( skillName( k ), 22 * s ), y + 13 * s, 6 * s, fade( Accent, a ) );
                m_ui.text( std::string( "Lv " ) + std::to_string( lv ), px + 270 * s, y, 22 * s, fade( Accent, a ) );
                bar( px + 340 * s, y + 7 * s, 200 * s, 13 * s, into, fade( { 120, 180, 255, 255 }, a ) );
                float size = 17 * s;
                const std::string effect = skillEffect( k );
                if ( m_ui.width( effect, size ) > pw - 580 * s ) size = size * ( pw - 580 * s ) / m_ui.width( effect, size );
                m_ui.text( effect, px + 560 * s, y + ( 22 * s - size ) * 0.5f, size, fade( Dim, a ) );
                y += 42 * s;
            }
            drawDiamond( px + 32 * s, y + 18 * s, 5 * s, fade( Accent, a ) );
            m_ui.text( L( "= Trainingsschwerpunkt: dieser Wert w\xC3\xA4" "chst mit jedem Rennen ein St\xC3\xBC" "ck mit (im Hub einstellen).",
                          "= training focus: this skill grows a little with every race (set it in the hub)." ),
                       px + 48 * s, y + 6 * s, 18 * s, fade( Dim, a ) );
        }
        m_ui.text( L( "Pfeile links/rechts: Seite    ", "Arrows left/right: page    " ) + act + "/" + back + L( ": zur\xC3\xBC" "ck", ": back" ), w * 0.5f, h - 56 * s, 22 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    default: break;
    }
}

}   // namespace coldgold

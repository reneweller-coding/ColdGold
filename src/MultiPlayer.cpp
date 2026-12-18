/**
 * @file MultiPlayer.cpp
 * @brief Players' colours, seats, the split screen's layout and its chips (see MultiPlayer.h).
 * @author Rene Weller
 */
#include "MultiPlayer.h"

#include "Lang.h"
#include "Race.h"
#include "Sport.h"

#include <algorithm>

namespace coldgold
{

int maxPlayersOf( int discipline )
{
    return discipline == D_SKICROSS || discipline == D_SHORTTRACK || discipline == D_SNOWBOARDCROSS ? MaxPlayers : 2;
}

Color playerColor( int player )
{
    static const Color colors[MaxPlayers] = { { 215, 40, 48, 255 }, { 40, 100, 225, 255 }, { 40, 175, 80, 255 }, { 245, 200, 35, 255 } };
    return colors[std::clamp( player, 0, MaxPlayers - 1 )];
}

void SeatsS::assign( int players )
{
    int pads[MaxPlayers] = {};
    m_pads = 0;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) && m_pads < MaxPlayers ) pads[m_pads++] = i;
    bool keysTaken = false;
    for ( int p = 0; p < MaxPlayers; ++p )
    {
        SeatS seat;
        if ( p < players )
        {
            if ( p < m_pads )
                seat.m_pad = pads[p];
            else if ( !keysTaken || players == 2 )
            {
                seat.m_keys = true;
                keysTaken = true;
            }
            else
                seat.m_computer = true;
        }
        m_seat[p] = seat;
    }
}

std::string SeatsS::label( int player, int players ) const
{
    const SeatS &s = m_seat[std::clamp( player, 0, MaxPlayers - 1 )];
    if ( s.m_pad >= 0 ) return std::string( L( "Gamepad ", "Gamepad " ) ) + std::to_string( s.m_pad + 1 );
    if ( s.m_keys )
    {
        if ( players == 2 && m_pads == 0 )
            return player == 0 ? std::string( L( "Tastatur (belegte Tasten)", "Keyboard (bound keys)" ) )
                               : std::string( L( "Tastatur (Pfeile, Enter)", "Keyboard (arrows, Enter)" ) );
        return L( "Tastatur", "Keyboard" );
    }
    return L( "Computer", "Computer" );
}

Rectangle viewCell( int index, int views, float w, float h )
{
    if ( views <= 1 ) return { 0.0f, 0.0f, w, h };
    if ( views == 2 ) return { 0.0f, index * h * 0.5f, w, h * 0.5f };
    return { ( index % 2 ) * w * 0.5f, ( index / 2 ) * h * 0.5f, w * 0.5f, h * 0.5f };
}

void drawPlayerChip( const Ui &ui, Rectangle area, int player, int players, const std::string &device, float s, float top )
{
    const std::string text = Race::humanName( player, players ) + "  \xC2\xB7  " + device;
    const float       cw = std::min( area.width - 20 * s, ( 34.0f + 11.0f * static_cast<float>( text.size() ) ) * s );
    const float       cx = area.x + area.width * 0.5f, y = area.y + top * s;
    const Rectangle   chip = { cx - cw * 0.5f, y, cw, 30 * s };
    ui.panel( chip, { 10, 18, 34, 190 } );
    DrawRectangleRec( { chip.x, chip.y, 7 * s, chip.height }, playerColor( player ) );
    ui.text( text, cx + 3 * s, y + 4 * s, 18 * s, { 250, 250, 252, 255 }, AlignE::CENTER );
}

void drawSeams( int views, float w, float h )
{
    const Color seam = { 10, 14, 24, 255 };
    if ( views == 2 )
        DrawRectangle( 0, static_cast<int>( h * 0.5f ) - 2, static_cast<int>( w ), 4, seam );
    else if ( views > 2 )
    {
        DrawRectangle( 0, static_cast<int>( h * 0.5f ) - 2, static_cast<int>( w ), 4, seam );
        DrawRectangle( static_cast<int>( w * 0.5f ) - 2, 0, 4, static_cast<int>( h ), seam );
    }
}

}   // namespace coldgold

/**
 * @file Party.h
 * @brief The party evening "Winterabend": up to four players on one machine, five to eight short events picked from all
 *        the sports (one jump, one run, one end of curling, a sprint heat, a big air run ...), each player takes his turn
 *        on the hot seat, the places of an event become points (ten for the best), every player has one joker for double
 *        points, and a funny line goes with every event. This file is the rules and the lines (no window), so the check
 *        can play whole evenings; the screens and the running of the events are in GameParty.cpp.
 * @author Rene Weller
 */
#pragma once

#include <string>
#include <vector>

namespace coldgold
{

struct VerdictS;

/** @brief How many players an evening has at most. */
constexpr int PartyMaxPlayers = 4;

/** @brief The fewest and the most events of an evening. */
constexpr int PartyMinEvents = 5, PartyMaxEvents = 8;

/** @brief One event of the evening: what is raced and where. */
struct PartyEventS
{
    int m_discipline = 0;   ///< a DisciplineE
    int m_place = 0;        ///< where (the discipline's own list)
};

/** @brief One player of the evening. */
struct PartyPlayerS
{
    std::string      m_name;                ///< shown name ("Spieler 1")
    int              m_points = 0;          ///< points so far
    bool             m_jokerUsed = false;   ///< the joker is played (it counts once)
    int              m_jokerEvent = -1;     ///< ... in this event
    std::vector<int> m_places;              ///< his place in each event so far (0: none)
    std::vector<int> m_gained;              ///< the points each event gave him
};

/** @brief The evening. */
struct PartyS
{
    unsigned                  m_seed = 1;          ///< its randomness (the events, the lines)
    int                       m_players = 2;       ///< how many play (2 .. PartyMaxPlayers)
    bool                      m_female = false;    ///< the women's or the men's fields
    int                       m_difficulty = 1;    ///< the computer's strength
    std::vector<PartyPlayerS> m_p;                 ///< the players
    std::vector<PartyEventS>  m_events;            ///< the events in their order
    int                       m_event = 0;         ///< the event coming (m_events.size(): over)
    int                       m_up = 0;            ///< the player to run in it
    std::vector<int>          m_now;               ///< the places of the players in the event on now (0: not run yet)
    bool                      m_jokerNow[PartyMaxPlayers] = {};   ///< the player plays his joker in the event coming
};

/** @return the disciplines an evening is made from (every sport with a quick form), in the menu's order */
const std::vector<int> &partySports();

/**
 * @brief Sets up an evening.
 * @param[out] p           the evening
 * @param[in]  players     2 .. 4
 * @param[in]  events      5 .. 8
 * @param[in]  seed        its randomness
 * @param[in]  female      the women's fields
 * @param[in]  difficulty  0 .. 2
 */
void partyBegin( PartyS &p, int players, int events, unsigned seed, bool female, int difficulty );

/**
 * @param[in] p  the evening
 * @return every event has been run
 */
bool partyOver( const PartyS &p );

/**
 * @brief The joker of a player: put on the event coming, or taken back before it starts. It can be played once in an evening.
 * @param[in,out] p       the evening
 * @param[in]     player  the player
 * @return the joker is on now
 */
bool partyJokerToggle( PartyS &p, int player );

/**
 * @brief A player has run his turn.
 * @param[in,out] p      the evening
 * @param[in]     place  his place in the event (0: no result)
 * @return the next player is up in the same event; false when the event is over (partyScore() is due)
 */
bool partyRunDone( PartyS &p, int place );

/**
 * @brief The event is over: the places become points (the best ten, the others by the table; equal places share; the joker
 *        doubles), the evening goes on to the next event.
 * @param[in,out] p  the evening
 */
void partyScore( PartyS &p );

/**
 * @param[in] players  how many play
 * @param[in] rank     the rank in an event (0 the best)
 * @return the points that rank gives
 */
int partyRankPoints( int players, int rank );

/**
 * @param[in] p  the evening
 * @return the players, the one with the most points first (equal points: more event wins, then the order of play)
 */
std::vector<int> partyStanding( const PartyS &p );

/**
 * @param[in] p  the evening
 * @return the players at the top: one, or several when nothing separates them
 */
std::vector<int> partyWinners( const PartyS &p );

/**
 * @param[in] p       the evening
 * @param[in] player  a player
 * @return how many events a player won (a shared first place counts for each)
 */
int partyWins( const PartyS &p, int player );

/**
 * @param[in] discipline  a DisciplineE
 * @param[in] variant     which of its lines
 * @return a short funny line about the event, in the language in use
 */
std::string partyEventLine( int discipline, unsigned variant );

/**
 * @param[in] p      the evening
 * @param[in] event  an event already run
 * @return a short funny line about how it went (the winner, the last, the joker), in the language in use
 */
std::string partyResultLine( const PartyS &p, int event );

/**
 * @param[in] p  the evening (over)
 * @return the line of the final ceremony
 */
std::string partyFinalLine( const PartyS &p );

/**
 * @brief The party's checks: whole evenings with four computer players are played; the points add up, a joker counts once and
 *        doubles, the winner is the one with the most points, every event has a line in both languages.
 * @param[in,out] v  the verdict
 */
void checkParty( VerdictS &v );

}   // namespace coldgold

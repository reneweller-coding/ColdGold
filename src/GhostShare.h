/**
 * @file GhostShare.h
 * @brief Ghosts to share: the best run of a place is written as a small self-describing file (the player's name, the
 *        sport, the place, the time, the version and a checksum) into <dataDir>/ghosts/export/, and the files a player drops
 *        into <dataDir>/ghosts/import/ are checked (never trusted: version, sport, place, sizes, numbers, checksum) and can
 *        be chosen to race against ("Geist: <Name>"). The rules and the files only (no window); the page is GameGhosts.cpp.
 * @author Rene Weller
 */
#pragma once

#include "Ghost.h"

#include <string>
#include <vector>

namespace coldgold
{

struct VerdictS;

/** @brief The most a shared ghost may hold. */
constexpr int    GhostShareMaxFrames = 20000;             ///< frames (eleven minutes at 30 a second)
constexpr size_t GhostShareMaxBytes = 2u * 1024u * 1024u; ///< bytes of a file
constexpr size_t GhostShareMaxName = 24;                  ///< bytes of the player's name

/** @brief A ghost from a shared file. */
struct SharedGhostS
{
    std::string m_file;          ///< its file name (in the import folder; "" when made in memory)
    std::string m_name;          ///< the player's name
    std::string m_kind;          ///< the sport's ghost kind ("downhill", "bob", "jump" ...)
    std::string m_place;         ///< the place's key, as the sport keeps its own ghost under it
    float       m_time = 0.0f;   ///< the run's time (s)
    Ghost       m_ghost;         ///< the run
};

/** @brief A best run of the player's own that can be exported. */
struct OwnGhostS
{
    std::string m_kind;          ///< the sport's ghost kind
    std::string m_place;         ///< the place's key
    float       m_time = 0.0f;   ///< its time (s)
};

/** @return the ghost kinds that can be shared (and raced against): downhill, giant, bob, skeleton, luge, jump */
const std::vector<std::string> &ghostKinds();

/**
 * @param[in] kind  a ghost kind
 * @return the keys of its places (as the sport saves its ghost under them); none for a kind that is not shared
 */
std::vector<std::string> ghostPlaces( const std::string &kind );

/**
 * @param[in] kind  a ghost kind
 * @return the sport's name in the language in use
 */
std::string ghostKindName( const std::string &kind );

/** @return the folder exported ghosts are written to (UTF-8, ends without a slash) */
std::string ghostExportDir();

/** @return the folder ghosts to import are read from */
std::string ghostImportDir();

/**
 * @brief Makes the bytes of a shared ghost's file.
 * @param[in] ghost  the run
 * @param[in] name   the player's name (cleaned and cut)
 * @param[in] kind   its ghost kind
 * @param[in] place  its place's key
 * @return the file's bytes (empty when the ghost is empty or too long)
 */
std::string ghostEncode( const Ghost &ghost, const std::string &name, const std::string &kind, const std::string &place );

/**
 * @brief Reads the bytes of a shared ghost's file, checking everything: the mark and the version, the sport and the place
 *        exist, the name, the time, the frames' count and size, every number finite and in its range, the times in their
 *        order, the checksum. Nothing in it is trusted before.
 * @param[in]  bytes  the file's bytes
 * @param[out] out    the ghost (on success)
 * @param[out] why    why it was refused (in the language in use; may be null)
 * @return it is a good ghost
 */
bool ghostDecode( const std::string &bytes, SharedGhostS &out, std::string *why );

/** @return the player's own best runs kept in the ghosts folder, of the shared kinds, by sport and place */
std::vector<OwnGhostS> ghostOwn();

/**
 * @brief Exports the player's best run of a place.
 * @param[in]  kind   a ghost kind
 * @param[in]  place  a place's key
 * @param[in]  name   the player's name for the file
 * @param[out] file   the file written (its name; may be null)
 * @return written
 */
bool ghostExport( const std::string &kind, const std::string &place, const std::string &name, std::string *file );

/**
 * @brief The good ghosts in the import folder (files too big, or not good, are counted and left alone).
 * @param[out] refused  how many files were refused (may be null)
 * @return the ghosts, by sport, place and time
 */
std::vector<SharedGhostS> ghostImports( int *refused );

/**
 * @param[in] file  an imported ghost's file name
 * @return it is chosen to race against
 */
bool ghostIsChosen( const std::string &file );

/**
 * @brief Chooses an imported ghost to race against at its place (one per place: another one of the place is unchosen),
 *        or unchooses it. Kept in <dataDir>/ghosts/import/chosen.txt.
 * @param[in] ghost  the imported ghost
 * @param[in] on     chosen
 */
void ghostChoose( const SharedGhostS &ghost, bool on );

/**
 * @brief The ghost chosen to race against at a place, if any: a sport calls it after loading its own.
 * @param[in]     kind   the ghost kind
 * @param[in]     place  the place's key
 * @param[in,out] ghost  the ghost to race (replaced when one is chosen)
 * @param[out]    name   the chosen ghost's player ("" when none)
 * @return one was chosen and is good
 */
bool ghostChosen( const std::string &kind, const std::string &place, Ghost &ghost, std::string &name );

/**
 * @param[in] name  an imported ghost's player
 * @return the name for the gap's small panel: at most ten bytes, cut between two letters, and a space
 */
std::string ghostLabel( const std::string &name );

/**
 * @brief The checks of the shared ghosts: a file is written and read back the same; thousands of broken, cut, grown and
 *        random files are refused without a crash; a wrong version, sport, place, checksum or count is refused.
 * @param[in,out] v  the verdict
 */
void checkGhostShare( VerdictS &v );

}   // namespace coldgold

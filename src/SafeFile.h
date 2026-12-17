/**
 * @file SafeFile.h
 * @brief Files that survive a crash and a full disk: written beside the file first, checked, then renamed over it, with
 *        the file before it kept as `<name>.bak`; read from that backup when the file itself is broken. Settings and the
 *        careers use it.
 * @author Rene Weller
 */
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace coldgold
{

/** @brief Tells whether a file's text is whole (complete and of this program's format). */
using FileValidatorT = std::function<bool( const std::string & )>;

/**
 * @param[in] file  a file
 * @return its backup's path (the name and ".bak")
 */
std::filesystem::path backupOf( const std::filesystem::path &file );

/**
 * @brief Writes a file safely: the text goes to `<file>.tmp` first and is read back and checked; then the file as it was
 *        (if it was whole) becomes `<file>.bak`, and the new one is renamed over it. Whatever goes wrong, a whole file
 *        (the old one, the backup or the new one) is left.
 * @param[in] file     the file
 * @param[in] content  what to write
 * @param[in] valid    tells a whole text from a broken one (null: any non-empty text)
 * @return it is written
 */
bool writeSafely( const std::filesystem::path &file, const std::string &content, const FileValidatorT &valid = {} );

/**
 * @brief Reads a file; when it is missing or broken, its backup.
 * @param[in]  file        the file
 * @param[out] content     its text
 * @param[in]  valid       tells a whole text from a broken one (null: any non-empty text)
 * @param[out] fromBackup  the backup was read (may be null)
 * @return a whole text was found
 */
bool readSafely( const std::filesystem::path &file, std::string &content, const FileValidatorT &valid = {}, bool *fromBackup = nullptr );

}   // namespace coldgold

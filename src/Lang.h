/**
 * @file Lang.h
 * @brief The language of the texts. Every shown text is written as L( "deutsch", "english" ); French, Italian and
 *        Norwegian translate the English text through a table (lang/<code>.tsv, built into the program), so the code
 *        names only the two languages it was written in.
 * @author Rene Weller
 */
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace coldgold
{

/** @brief The languages (the order of the option and the settings file's number). */
enum class LangE : int
{
    DE = 0,    ///< Deutsch
    EN = 1,    ///< English
    FR = 2,    ///< French: the English translated
    IT = 3,    ///< Italian: the English translated
    NO = 4,    ///< Norwegian (bokmaal): the English translated
    COUNT = 5  ///< how many
};

/**
 * @return the language the code's own choices follow: DE or EN. The translated languages answer EN, so a line the code
 *         builds in the English order ("Round 2") is built so for them too, its pieces going through L().
 */
LangE language();

/** @return the language chosen (one of all five) */
LangE chosenLanguage();

/**
 * @brief Sets the language (a translated one reads its table the first time).
 * @param[in] lang  the language
 */
void setLanguage( LangE lang );

/**
 * @param[in] lang  a language
 * @return its name in itself ("Deutsch", "Norsk"), for the option
 */
const char *languageName( LangE lang );

/**
 * @param[in] lang  a language
 * @return its code ("de", "en", "fr", "it", "no"): the option --lang and the table's file name
 */
const char *languageCode( LangE lang );

/**
 * @param[in] code  "de", "en", "fr", "it" or "no" (also "nb")
 * @return its language as the settings' number, -1 when unknown
 */
int languageOfCode( const std::string &code );

/** @return numbers are written with a decimal comma (German, French, Italian, Norwegian; not English) */
bool decimalComma();

/**
 * @brief The English text in the chosen translated language.
 * @param[in] en  the English text
 * @return the translation, or the English itself when the table lacks it (or the language is German or English)
 */
const char *translate( const char *en );

/**
 * @brief A text in the language in use.
 * @param[in] de  German
 * @param[in] en  English (also the key of the translated languages)
 * @return the one to show
 */
inline const char *L( const char *de, const char *en )
{
    const LangE lang = chosenLanguage();
    return lang == LangE::DE ? de : lang == LangE::EN ? en : translate( en );
}

/**
 * @brief An ordinal number with the piece after it ("3. Salto", "3. flip", "3e salto"), the piece through L(). French
 *        writes the first one apart: "1er salto", "1re manche" (the piece's own "e" becomes "er" or "re").
 * @param[in] n         the number
 * @param[in] de        the piece in German (". Salto ")
 * @param[in] en        ... in English, the key of the translations (". flip ")
 * @param[in] feminine  French: the noun after it is feminine (la manche, la place)
 * @return the number and the piece
 */
std::string ordinal( int n, const char *de, const char *en, bool feminine = false );

/** @brief A language file's lines as written, for the check (src/LangCheck.cpp). */
struct LangFileS
{
    bool                                             m_found = false;   ///< the file is built into the program
    std::vector<std::pair<std::string, std::string>> m_lines;           ///< english and translation ("=": English kept)
    std::vector<std::string>                         m_duplicates;      ///< keys written twice
};

/**
 * @param[in] lang  a translated language
 * @return its file's lines
 */
LangFileS readLanguageFile( LangE lang );

}   // namespace coldgold

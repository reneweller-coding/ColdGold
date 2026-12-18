/**
 * @file SportRegistry.cpp
 * @brief The disciplines in their own files, and the stand-in for one still to come.
 * @author Rene Weller
 */
#include "SportRegistry.h"

#include "BigAir.h"
#include "Eisstock.h"
#include "FigSkate.h"
#include "Freestyle.h"
#include "Halfpipe.h"
#include "Lang.h"
#include "SkiCross.h"
#include "SnowboardCross.h"
#include "Skating.h"
#include "Skimo.h"
#include "Slalom.h"
#include "Slopestyle.h"
#include "XcSprint.h"

namespace coldgold
{

namespace
{

/** @brief A discipline still to come: its name on a quiet picture; any button goes back. */
class Placeholder : public Sport
{
public:
    /**
     * @param[in] nameDe  its name, German
     * @param[in] nameEn  its name, English
     */
    Placeholder( const char *nameDe, const char *nameEn ) : m_nameDe( nameDe ), m_nameEn( nameEn ) {}

    void frame( SportContextS &c, const InputS &in, float dt ) override
    {
        ( void )c;
        m_time += dt;
        if ( m_time > 0.3f && ( in.m_accept || in.m_back || in.m_pause ) ) m_done = true;
        if ( c.m_launch.m_demo && m_time > 4.0f ) m_done = true;
    }

    void draw( SportContextS &c ) override
    {
        const float s = Ui::scale();
        const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
        ClearBackground( { 14, 22, 40, 255 } );
        c.m_ui.text( L( m_nameDe, m_nameEn ), w * 0.5f, h * 0.40f, 56 * s, { 236, 240, 248, 255 }, AlignE::CENTER );
        c.m_ui.text( L( "kommt bald", "coming soon" ), w * 0.5f, h * 0.40f + 70 * s, 28 * s, { 150, 160, 180, 255 }, AlignE::CENTER );
    }

    bool done() const override { return m_done; }

private:
    const char *m_nameDe;    ///< its name, German
    const char *m_nameEn;    ///< its name, English
    float       m_time = 0.0f;   ///< seconds shown
    bool        m_done = false;  ///< back to the menu
};

}   // namespace

const std::vector<const SportInfoS *> &newSports()
{
    static const std::vector<const SportInfoS *> all = { &slalomInfo(),       &parallelInfo(), &skiCrossInfo(),
                                                         &speedSkatingInfo(), &shortTrackInfo(), &aerialsInfo(),
                                                         &mogulsInfo(),       &skimoInfo(),    &eisstockInfo(),
                                                         &xcSprintInfo(),     &bigAirInfo(),   &halfpipeInfo(),
                                                         &snowboardCrossInfo(), &slopestyleInfo(),
                                                         &figSkateInfo() };
    return all;
}

const SportInfoS *sportInfo( int discipline )
{
    for ( const SportInfoS *s : newSports() )
        if ( s->m_discipline == discipline ) return s;
    return nullptr;
}

std::unique_ptr<Sport> makePlaceholder( SportContextS &c, const char *nameDe, const char *nameEn )
{
    ( void )c;
    return std::make_unique<Placeholder>( nameDe, nameEn );
}

}   // namespace coldgold

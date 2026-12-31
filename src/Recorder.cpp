/**
 * @file Recorder.cpp
 * @brief A film of the game: evenly spaced pictures and the sound to them.
 * @author Rene Weller
 */
#include "Recorder.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

// Added to raudio.c for this (marked "Cold Gold" there).
extern "C" void SetAudioOffline( void );
extern "C" int  PullAudioOffline( float *frames, int count );

namespace coldgold
{

Recorder::Recorder()
{
    const char *step = std::getenv( "COLDGOLD_STEP" ), *film = std::getenv( "COLDGOLD_FILM" ), *wav = std::getenv( "COLDGOLD_WAV" );
    if ( !step ) return;
    m_step = std::clamp( static_cast<float>( std::atof( step ) ), 0.0f, 0.05f );
    if ( m_step <= 0.0f ) return;
    if ( film && std::sscanf( film, "%lf,%lf", &m_start, &m_length ) == 2 )
    {
#ifdef _WIN32
        _setmode( _fileno( stderr ), _O_BINARY );
#endif
    }
    else
        m_length = 0.0;
    if ( wav && *wav )
    {
        m_wav = wav;
        SetAudioOffline();
    }
}

void Recorder::picture()
{
    if ( m_step <= 0.0f ) return;
    const bool inFilm = m_length <= 0.0 || ( m_time >= m_start && !done() );
    if ( m_length > 0.0 && inFilm )
    {
        const int      w = GetRenderWidth(), h = GetRenderHeight();
        unsigned char *pixels = rlReadScreenPixels( w, h );
        std::fwrite( pixels, 4, static_cast<size_t>( w ) * h, stderr );
        std::fflush( stderr );
        MemFree( pixels );
    }
    m_time += m_step;
    if ( m_wav.empty() || !IsAudioDeviceReady() ) return;
    float     buffer[2 * 512];
    const int rate = PullAudioOffline( nullptr, 0 );
    m_due += static_cast<double>( m_step ) * rate;
    while ( m_pulled < static_cast<long long>( m_due ) )
    {
        const int count = static_cast<int>( std::min<long long>( static_cast<long long>( m_due ) - m_pulled, 512 ) );
        PullAudioOffline( buffer, count );
        m_pulled += count;
        if ( inFilm )
            for ( int i = 0; i < 2 * count; ++i ) m_samples.push_back( static_cast<short>( std::lround( std::clamp( buffer[i], -1.0f, 1.0f ) * 32767.0f ) ) );
    }
}

void Recorder::write() const
{
    if ( m_wav.empty() || m_samples.empty() ) return;
    Wave wave = {};
    wave.frameCount = static_cast<unsigned int>( m_samples.size() / 2 );
    wave.sampleRate = static_cast<unsigned int>( PullAudioOffline( nullptr, 0 ) );
    wave.sampleSize = 16;
    wave.channels = 2;
    wave.data = const_cast<short *>( m_samples.data() );
    ExportWave( wave, m_wav.c_str() );
}

}   // namespace coldgold

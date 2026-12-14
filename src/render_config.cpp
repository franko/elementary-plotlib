#if defined (WIN32) || defined (CYGWIN)
#include <windows.h>
#include <shlobj.h>
#endif
#include <sys/stat.h>
#include <string>

#include "render_config.h"
#include "debug_priv.h"
#include "fatal.h"

#ifndef DISABLE_GAMMA_CORR
graphics::gamma_type graphics::gamma(1.5);
#endif
// Original values for the subpixel color filter. These are quite conservative
// to avoid color fringes.
// agg::lcd_distribution_lut graphics::subpixel_lut(3./9., 2./9., 1./9.);

// Slightly more agressive values with more weight to primary channel.
// Some people may notice colorer fringes but fonts looks sharper.
agg::lcd_distribution_lut graphics::subpixel_lut(0.448, 0.184, 0.092);

static thread_local bool fonts_initialized = false;
static thread_local agg::font_engine_freetype_int32 font_eng;
static thread_local agg::font_cache_manager<agg::font_engine_freetype_int32> font_man(font_eng);

#if defined (WIN32) || defined (CYGWIN)
const char *ttf_names[] = {"calibri.ttf", "arial.ttf", 0};
#elif __APPLE__
const char *ttf_names[] = {"Geneva.ttf", "NewYork.ttf", 0};
#define TTF_SYSTEM_DIR "/System/Library/Fonts/"
#else
const char *ttf_names[] = {"ubuntu-font-family/Ubuntu-R.ttf", "freefont/FreeSans.ttf", "ttf-dejavu/DejaVuSans.ttf", 0};
#define TTF_SYSTEM_DIR "/usr/share/fonts/truetype/"
#endif

#if defined (WIN32) || defined (CYGWIN)

#ifdef CYGWIN
#define MYWSTRUCT_STAT struct stat
#define MYWSTAT stat
#else
#define MYWSTRUCT_STAT struct _stat
#define MYWSTAT _stat
#endif

const char *graphics::get_font_name()
{
    static TCHAR pf[MAX_PATH + 32];
    SHGetFolderPath(0, CSIDL_FONTS, NULL, 0, pf);
    unsigned len = strlen(pf);
    pf[len++] = '\\';
    for (int k = 0; ttf_names[k]; k++)
    {
        const char* font_name = ttf_names[k];
        memcpy(pf + len, font_name, (strlen(font_name) + 1) * sizeof(char));
        MYWSTRUCT_STAT inf[1];
        int status = MYWSTAT(pf, inf);
        if (status == 0)
            return pf;
    }

    return 0;
}

#else

const char *graphics::get_font_name()
{
    const char* ttf_dir = TTF_SYSTEM_DIR;
    unsigned len = strlen(ttf_dir);
    static char pf[256];
    memcpy(pf, ttf_dir, len + 1);
    for (int k = 0; ttf_names[k]; k++)
    {
        const char* font_name = ttf_names[k];
        memcpy(pf + len, font_name, (strlen(font_name) + 1) * sizeof(char));
        struct stat inf[1];
        int status = stat(pf, inf);
        if (status == 0)
            return pf;
    }

    return 0;
}

#endif

int graphics::initialize_fonts()
{
    if (fonts_initialized)
        return 0;
    debug_log(1, "fonts not initialized, performing initialization");
    static const std::string font_name = [] {
        const char* path = graphics::get_font_name();
        if (!path)
            fatal_exception("cannot find a suitable truetype font");
        return std::string(path);
    }();
    agg::glyph_rendering gren = agg::glyph_ren_outline;
    if (!font_eng.load_font(font_name.c_str(), 0, gren))
        fatal_exception("cannot load truetype font");
    font_eng.hinting(true);
    fonts_initialized = true;
    return 0;
}

agg::font_engine_freetype_int32& graphics::font_engine()
{
    initialize_fonts();
    return font_eng;
}

agg::font_cache_manager<agg::font_engine_freetype_int32>& graphics::font_manager()
{
    initialize_fonts();
    return font_man;
}

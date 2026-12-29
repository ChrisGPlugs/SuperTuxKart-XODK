// $Id: user_config.hpp 3027 2009-01-22 12:02:40Z hikerstk $
//
//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2006 SuperTuxKart-Team
//  Modelled after Supertux's configfile.h
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#ifndef HEADER_USER_CONFIG_HPP
#define HEADER_USER_CONFIG_HPP

#define PLAYERS 4

/* The following config versions are currently used:
   0: the 0.2 release config file, without config-version number
      (so that defaults to 0)
   1: Removed singleWindowMenu, newKeyboardStyle, oldStatusDisplay,
      added config-version number
      Version 1 can read version 0 without any problems, so 
      SUPPORTED_CONFIG_VERSION is 0.
   2: Changed to SDL keyboard bindings
   3: Added username (userid was used for ALL players)
   4: Added username per player
   5: Enabled jumping, which might cause a problem with old
      config files (which have an unused entry for jump defined
      --> if a kart control for (say) player 2 uses the same key as
      jump for player 1, this problem is not noticed in 0.3, but will
      cause an undefined game action now
   6: Added stick configurations.
*/
#define CURRENT_CONFIG_VERSION   7

#include <string>
#include <map>
#include <vector>
#include "input.hpp"
#include "player.hpp"
#include "lisp/lisp.hpp"
#include "lisp/parser.hpp"
#include "lisp/writer.hpp"

class ActionMap;
struct Input;

/** Class for managing general STK user configuration data. */
class UserConfig
{
public:
    /** Stores information about joystick and gamepads. */
    class StickConfig
    {
    public:
        std::string  m_id;
        int          m_preferredIndex;
        int          m_deadzone;
        StickConfig(const std::string &id) : m_id(id) {}
    };

private:
    // This class stores the last used input configuration (i.e. which action
    // is used for left, right, ..., look back) for a certain input
    // device (i.e. keyboard, joystick, ...)
    struct InputConfiguration
    {
        Input m_input[KC_COUNT];
    };
    // The mapping of input device name to the last used configuration.
    // Note that std::map can not be used with Input[KC_COUNT] as 2nd
    // parameter
    std::map<std::string, InputConfiguration> m_last_input_configuration;

    std::string getInputDeviceName(int player_index) const;

    std::vector <StickConfig *> m_stickconfigs;

    typedef struct
    {
        int count;
        Input inputs[4];
    } InputMapEntry;

    /** Filename of the user config file. */
    std::string m_filename;

    /** Stores the GameAction->Input mappings in a way that is suitable for
     * quick modification of the mappings. Internally this allows multiple
     * Input instances per GameAction but the public methods allow only one
     * mapping.
     *
     * It is named after what is put in as values.
     */
    InputMapEntry m_input_map[GA_COUNT];
#ifdef XODK
    /** The players' controls as setXboxPadDefaults made them (keyboard keys
     *  included), for Player Config's "Reset to defaults". */
    InputMapEntry m_xbox_defaults[GA_LAST_KARTACTION - GA_FIRST_KARTACTION + 1];
#endif

    void        setFilename      ();
    int         CheckAndCreateDir();

    // Attributes which have setter/getter
    int         m_sfx;
    int         m_music;
#ifdef XODK
    int         m_music_volume;   // the Sound menu's music volume: 0 (off) to 10 (full), 6 by default
    int         m_effects_volume; // the effects volume: 0 (off) to 10 (full), 9 by default
    int         m_engine_volume;  // the engines, a proportion of the effects volume: 0 to 10, 9 by default
    int         m_nitro_style;    // Display Settings' nitro effect: NITRO_CLASSIC or NITRO_MODERN (by default)
    int         m_smoke_style;    // and the skid smoke: NITRO_CLASSIC or NITRO_MODERN (by default)
    int         m_nitro_fade;     // Display Settings' nitro fade: 1 the particles fade (drawn unlit), 0 not (by default)
    int         m_smoke_density;  // the modern smoke's opacity, 10 to 100 % of its full look in tens (50 by default)
    int         m_colour_bits;    // Display Settings' screen colour: 32 (by default) or 16 (R5G6B5), from the next start
    int         m_colour_bits_in_use; // what the screen was made with (sdldrv.cpp; not saved)
#endif
    std::string m_warning;
    /** Default number of karts. */
    int         m_num_karts;
    /** Default number of laps. */
    int         m_num_laps;
    /** Default difficulty. */
    int         m_difficulty;

    /** Index of current background image. */
    int         m_background_index;

    void readStickConfigs(const lisp::Lisp *);
    void readLastInputConfigurations(const lisp::Lisp *);

    void writeStickConfigs(lisp::Writer *);
    void writeLastInputConfigurations(lisp::Writer *);

#ifdef XODK
    void setXboxPadDefaults();
#endif
    void readPlayerInput(const lisp::Lisp *,
                         const std::string& node,
                         KartAction ka,
                         int);

    void writePlayerInput(lisp::Writer *,
                          const std::string &node,
                          KartAction,
                          int);


    void readInputNode(const lisp::Lisp *,
                       const std::string &node,
                       GameAction);

    Input readInput(const lisp::Lisp* nodeReader);

    void writeInputNode(lisp::Writer *,
                        const std::string &node,
                        GameAction);

    void writeInput(lisp::Writer *writer, const Input &input);

    /** Iterates through the input mapping and unsets all
     * where the given input occurs.
     *
     * This makes sure an input is not bound multiple times.
     */
    void unsetDuplicates(GameAction, const Input &);
#ifdef XODK
    void removeInput(InputMapEntry &, const Input &);
#endif

    /** Creates an GameAction->Input mapping with one Input */
    void set(GameAction, const Input &);

    /** Creates an GameAction->Input mapping with two Inputs */
    void set(GameAction, const Input &, const Input &);

    /** Creates an GameAction->Input mapping with three Inputs */
    void set(GameAction, const Input &, const Input &, const Input &);

    /** Creates an GameAction->Input mapping with four Inputs */
    void set(GameAction, const Input &, const Input &, const Input &, const Input &);

    std::string getInputAsString(const Input &);

    /** Creates an ActionMap for the GameAction values of the specified
     * range.
     */
    ActionMap *newActionMap(const int, const int);

    /** Sets the Input for the given GameAction. Includes a check for
     * duplicates and automatic removing of the other candidate(s).
     *
     * For use when reading from file.
     */
    void setInput(GameAction, const Input &);

public:
    enum UC_Mode {UC_ENABLE, UC_DISABLE, UC_TEMPORARY_DISABLE};

    // Attributes that are accessed directly.
    bool        m_gamepad_debug;
    int         m_track_debug;
    bool        m_bullet_debug;
    bool        m_fullscreen;
    bool        m_no_start_screen;
    bool        m_graphical_effects;
    bool        m_display_fps;
    int         m_profile;         // Positive number: time in seconds, neg: # laps. (used to profile AI)
    bool        m_print_kart_sizes; // print all kart sizes
                                   // 0 if no profiling. Never saved in config file!
    float       m_sfx_volume;
    int         m_max_fps;
    std::string m_item_style;
    std::string m_username;
    std::string m_background_music;
    std::string m_kart_group;      /**< Kart group used last.        */
    std::string m_track_group;     /**< Track group used last.       */
    std::string m_last_track;      /**< name of the last track used. */
    std::string m_server_address;
    int         m_server_port;
    bool        m_use_kph;
    int         m_width;
    int         m_height;
    int         m_prev_width;
    int         m_prev_height;
    bool        m_prev_windowed;
    bool        m_crashed;
#ifdef XODK
    /** The player picked the screen size in Options, Display. Until then the game starts at 720p where the console
     *  offers it (sdldrv.cpp), else 640x480. */
    bool        m_xodk_size_chosen;
    /** Two-player split screen side by side (true, picked in the Splitscreen menu) or one above the other (false, as
     *  upstream). PORT_NOTES.md, vertical split. */
    bool        m_xodk_split_vertical;
#endif
    std::vector<std::string>
                m_blacklist_res;
    Player      m_player[PLAYERS];
    bool        m_log_errors;

         UserConfig();
         UserConfig(const std::string& filename);
        ~UserConfig();
    void setDefaults();
    void setMusic(int m)                  { m_music        =  m;        }
    void setSFX(int m)                    { m_sfx          =  m;        }
    bool doMusic() const                  { return m_music == UC_ENABLE;}
#ifdef XODK
    int  getMusicVolume() const           { return m_music_volume;      }
    void setMusicVolume(int v)            { m_music_volume = v;         }
    int  getEffectsVolume() const         { return m_effects_volume;    }
    void setEffectsVolume(int v)          { m_effects_volume = v;       }
    int  getEngineVolume() const          { return m_engine_volume;     }
    void setEngineVolume(int v)           { m_engine_volume = v;        }
    enum { NITRO_CLASSIC = 0, NITRO_MODERN = 1 };
    int  getNitroStyle() const            { return m_nitro_style;       }
    void setNitroStyle(int v)             { m_nitro_style = v;          }
    int  getSmokeStyle() const            { return m_smoke_style;       }
    void setSmokeStyle(int v)             { m_smoke_style = v;          }
    int  getNitroFade() const             { return m_nitro_fade;        }
    void setNitroFade(int v)              { m_nitro_fade = v;           }
    int  getSmokeDensity() const          { return m_smoke_density;     }
    void setSmokeDensity(int v)           { m_smoke_density = v;        }
    int  getColourBits() const            { return m_colour_bits;       }
    void setColourBits(int v)             { m_colour_bits = v;          }
    int  getColourBitsInUse() const       { return m_colour_bits_in_use; }
    void setColourBitsInUse(int v)        { m_colour_bits_in_use = v;   }
#endif
    bool doSFX()   const                  { return m_sfx   == UC_ENABLE;}
    /** Sets the default number of karts. This is only used to store
     *  this number in the user config file as a default next time. */
    void setDefaultNumKarts(int n)        { m_num_karts = n;            }
    /** Returns the default number of karts. */
    int  getDefaultNumKarts() const       { return m_num_karts;         }

    /** Sets the default number of laps. This is only used to store
     *  this number in the user config file as a default next time. */
    void setDefaultNumLaps(int n)         { m_num_laps = n;             }
    /** Returns the default number of laps. */
    int getDefaultNumLaps() const         { return m_num_laps;          }

    /** Sets the default difficulty. This is only used to store
     *  this number in the user config file as a default next time. */
    void setDefaultNumDifficulty(int n)   { m_difficulty = n;           }
    /** Returns the default difficulty. */
    int getDefaultDifficulty() const      { return m_difficulty;        }
    void nextBackgroundIndex();

    /** Get the index of the background image. */
    int   getBackgroundIndex() const      { return m_background_index;  }

    void  loadConfig();
    void  loadConfig(const std::string& filename);
    void  saveConfig()                    { saveConfig(m_filename);     }
    void  saveConfig(const std::string& filename);
    void  addStickConfig(UserConfig::StickConfig *sc)
                                          {m_stickconfigs.push_back(sc);}
    const std::vector<StickConfig *>
         *getStickConfigs() const         { return &m_stickconfigs;     }


    /** Retrieves a human readable string of the mapping for a GameAction */
    std::string getMappingAsString(GameAction);
    /** Retrieves a human readable string of the mapping for the given
      * player and KartAction.
      */
    std::string getMappingAsString(int, KartAction);
    
    /** Sets the Input for the given Player and KartAction. Includes a check
     * for duplicates and automatic removing of the other candidate(s).
     *
     * For use when sensing input.
     */
    void setInput(int player_number, KartAction ka, const Input &i0);
#ifdef XODK
    /** Player Config on the Xbox (PORT_NOTES.md, choosing the controller). */
    int  getPlayerPad(int player) const;
    void setPlayerPad(int player, int pad);
    void resetPlayerControls(int player);
    void addInput(int player, KartAction ka, const Input &input);
    void clearStickMotion(int player, KartAction ka);
    std::string getPadMappingAsString(int player, KartAction ka);
#endif
    const Input &getInput(int player_index, KartAction ka) const;

    /** Clears the mapping for a given Player and KartAction. */
    void  clearInput(int, KartAction);
    bool  isFixedInput(Input::InputType, int, int, int);
    const std::string
         &getWarning()                     { return m_warning;  }
    void  resetWarning()                   { m_warning="";      }
    void  setWarning(std::string& warning) { m_warning=warning; }
    
    /** Creates ActionMap for use in menu mode. */
    ActionMap *newMenuActionMap();

    /** Creates ActionMap for use in ingame mode. */
    ActionMap *newIngameActionMap();
    
};


extern UserConfig *user_config;

#endif

/*EOF*/

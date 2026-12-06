//  $Id: track_sel.cpp 3171 2009-02-18 22:23:03Z hikerstk $
//
//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2006 SuperTuxKart-Team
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

#include "gui/track_sel.hpp"

#include <sstream>

#include "race_manager.hpp"
#include "user_config.hpp"
#include "challenges/unlock_manager.hpp"
#include "gui/menu_manager.hpp"
#include "gui/widget_manager.hpp"
#include "tracks/track.hpp"
#include "tracks/track_manager.hpp"
#include "utils/translation.hpp"
#ifdef XODK
#  include <vector>
#  include "gui/font.hpp"
#endif

enum WidgetTokens
{
    WTOK_TITLE,

    WTOK_IMG0,
    WTOK_IMG1,
    WTOK_AUTHOR,
#ifdef XODK
    WTOK_AUTHOR2,
    WTOK_AUTHOR3,
#endif
    WTOK_UP,
    WTOK_DOWN,
    WTOK_EMPTY0  = 1000,
    WTOK_TRACK0  = 2000

};

#ifdef XODK
// The track's credits under its pictures, each line centred on them: up to
// three rows (WTOK_AUTHOR, 2, 3), the text split where its author split it
// ("\n") and wrapped at words to the rows' width (the user: the credits were
// cut off at the screen's bottom, not centred on the picture, and some long
// ones would read better on two lines). Upstream: one widget, its lines left
// aligned (Widget::draw).
static const int CREDIT_TOKENS[3] = {WTOK_AUTHOR, WTOK_AUTHOR2, WTOK_AUTHOR3};
static const int CREDIT_SIZE = 20;

static float creditWidth(const std::string &s)
{
    float l = 0, r = 0, b = 0, t = 0;
    font_gui->getBBox(s, CREDIT_SIZE, false, &l, &r, &b, &t);
    return r - l;
}

static void setCredits(std::string text)
{
    // Some .track files write the line break as the two characters \ and n.
    for (size_t at; (at = text.find("\\n")) != std::string::npos; ) text.replace(at, 2, "\n");
    int x = 0, y = 0, w = 300, h = 0;
    widget_manager->getWgtRect(WTOK_AUTHOR, &x, &y, &w, &h);
    const float max_width = w - 6.0f;    // PrintBold is a little wider than the plain text measured
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size())
    {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        const std::string paragraph = text.substr(start, end - start);
        // Too wide for one row but fits in two: split it after a comma if
        // there is one, otherwise where the two lines are nearest in width,
        // rather than leaving a single word on the second line.
        if (creditWidth(paragraph) > max_width)
        {
            size_t best = std::string::npos;
            float best_score = 1e9f;
            for (size_t sp = paragraph.find(' '); sp != std::string::npos; sp = paragraph.find(' ', sp + 1))
            {
                const float a = creditWidth(paragraph.substr(0, sp)), b = creditWidth(paragraph.substr(sp + 1));
                if (a > max_width || b > max_width) continue;
                const float score = (a > b ? a : b) - (paragraph[sp - 1] == ',' ? 1000.0f : 0.0f);
                if (score < best_score) { best_score = score; best = sp; }
            }
            if (best != std::string::npos)
            {
                lines.push_back(paragraph.substr(0, best));
                lines.push_back(paragraph.substr(best + 1));
                start = end + 1;
                continue;
            }
        }
        std::string line, word;
        for (size_t i = 0; i <= paragraph.size(); i++)
        {
            if (i < paragraph.size() && paragraph[i] != ' ') { word += paragraph[i]; continue; }
            if (word.empty()) continue;
            const std::string longer = line.empty() ? word : line + " " + word;
            if (line.empty() || creditWidth(longer) <= max_width) line = longer;
            else { lines.push_back(line); line = word; }
            word.clear();
        }
        if (!line.empty()) lines.push_back(line);
        start = end + 1;
    }
    while (lines.size() > 3)   // more than fits: the rest on the last row
    {
        lines[lines.size() - 2] += " " + lines.back();
        lines.pop_back();
    }
    for (int i = 0; i < 3; i++)
        widget_manager->setWgtText(CREDIT_TOKENS[i], i < (int)lines.size() ? lines[i] : "");
}   // setCredits
#endif

TrackSel::TrackSel()
{
    const int HEIGHT = 10;

    const float arrows_x = 0.15f;
    
    Widget *prev_widget=NULL, *w;
    w = widget_manager->addTextButtonWgt(WTOK_UP, 20, HEIGHT/2, "^");
    w->setPosition(WGT_DIR_FROM_RIGHT, arrows_x, WGT_DIR_UNDER_WIDGET, 0.12f);
    prev_widget = w;
    for (unsigned int i = 0; i <m_max_entries; i++)
    {
        float offset = (float)(m_max_entries-1)/2.0f+(float)abs((int)(i-(m_max_entries-1)/2))*0.7f+1.0f;
        w = widget_manager->addTextButtonWgt(WTOK_TRACK0+i, 40, HEIGHT, "");
#ifdef XODK
        // about 1.25 times upstream's small font (22 against 18), the user's choice: easier to read on a TV.
        widget_manager->setWgtTextSize(WTOK_TRACK0+i, (WidgetFontSize)22);
#else
        widget_manager->setWgtTextSize(WTOK_TRACK0+i, WGT_FNT_SML);
#endif
        w->setPosition(WGT_DIR_FROM_RIGHT, 0.03f*offset-0.12f, NULL, 
                       WGT_DIR_UNDER_WIDGET, 0.f, prev_widget);
        prev_widget = w;
    }   // for i
    widget_manager->sameWidth(WTOK_TRACK0, WTOK_TRACK0+m_max_entries-1);

    w = widget_manager->addTextButtonWgt(WTOK_DOWN, 20, HEIGHT/2, "v");
    w->setPosition(WGT_DIR_FROM_RIGHT, arrows_x, NULL, WGT_DIR_UNDER_WIDGET, 0, prev_widget);

    w = widget_manager->addImgWgt(WTOK_IMG0, 35, 29, 0);
#ifdef XODK
    // The pictures a little higher, to make room under them for the track's
    // credits, which at the screen's bottom were sometimes cut off (the user).
    w->setPosition(WGT_DIR_FROM_LEFT, 0.1f, WGT_DIR_FROM_TOP, 0.1f);
#else
    w->setPosition(WGT_DIR_FROM_LEFT, 0.1f, WGT_DIR_FROM_TOP, 0.2f);
#endif
    prev_widget = w;
    w = widget_manager->addImgWgt(WTOK_IMG1, 35, 35, 0);
    w->setPosition(WGT_DIR_FROM_LEFT, 0.1f, NULL, WGT_DIR_UNDER_WIDGET,0, prev_widget);
    prev_widget = w;
#ifdef XODK
    // Three rows wider than the pictures (up to the track list) and centred
    // on them (the pictures: 35% wide, 10% from the left), just under them.
    for (int i = 0; i < 3; i++)
    {
        w = widget_manager->addTextWgt(CREDIT_TOKENS[i], 51, 6, "" );
        widget_manager->setWgtTextSize(CREDIT_TOKENS[i], (WidgetFontSize)CREDIT_SIZE);
        widget_manager->hideWgtRect(CREDIT_TOKENS[i]);
        w->setPosition(WGT_DIR_FROM_LEFT, 0.02f, NULL, WGT_DIR_UNDER_WIDGET, i == 0 ? 0.02f : 0.0f, prev_widget);
        prev_widget = w;
    }
    if (false)
    {
#endif
    w = widget_manager->addTextWgt(WTOK_AUTHOR, 60, 9, "" );
    widget_manager->setWgtResizeToText(WTOK_AUTHOR, true);
    widget_manager->hideWgtRect(WTOK_AUTHOR);
    
    // Loop through all tracks to determine the longest description
    for(unsigned int i=0; i<track_manager->getNumberOfTracks(); i++)
    {
        widget_manager->setWgtText(WTOK_AUTHOR, track_manager->getTrack(i)->getDescription());
        w->resizeToText();
    }
    w->setPosition(WGT_DIR_FROM_LEFT, 0.1f, NULL, WGT_DIR_FROM_BOTTOM, 0.0f, prev_widget);
#ifdef XODK
    }   // if (false): upstream's single credits widget
#endif

    m_offset        = 0;
    switchGroup();
    m_current_track = -1;
    for(unsigned int i=0; i<m_index_avail_tracks.size(); i++)
    {
        // Ignore track groups (which are negative)
        if(m_index_avail_tracks[i]<0) continue;
        if(track_manager->getTrack(m_index_avail_tracks[i])->getIdent()==
            user_config->m_last_track)
        {
            m_offset = i-m_max_entries/2;
            break;
        }
    }
    updateScrollPosition();

    widget_manager->layout(WGT_AREA_TOP);
    // Make sure to select one track. The call to update() here is necessary,
    // since it guarantees that selectedWgt is indeed a track (otherwise the
    // manager might select e.g. arrow up, and then no track is displayed).
    widget_manager->setSelectedWgt(WTOK_TRACK0+(m_max_entries-1)/2);
    displayImages(0);
    //update(0);
}   // TrackSel

//-----------------------------------------------------------------------------
TrackSel::~TrackSel()
{
    widget_manager->reset();
}   // ~TrackSel

//-----------------------------------------------------------------------------
void TrackSel::updateScrollPosition()
{
    unsigned int start = 0, end=m_max_entries;
    if(m_index_avail_tracks.size()<m_max_entries)
    {
        start = (unsigned int)(m_max_entries-m_index_avail_tracks.size()+1)/2;
        end   = start+m_index_avail_tracks.size()-1;
    }

    for(unsigned int i=0; i<(unsigned int)m_max_entries; i++)
    {
        if(i<start || i>end)
        {
            widget_manager->hideWgtRect(WTOK_TRACK0+i);
            widget_manager->hideWgtText(WTOK_TRACK0+i);
            widget_manager->deactivateWgt(WTOK_TRACK0+i);
            continue;
        }
        // Make them visible again (e.g. after a change of groups)
        widget_manager->activateWgt(WTOK_TRACK0+i);
        widget_manager->showWgtRect(WTOK_TRACK0+i);
        widget_manager->showWgtText(WTOK_TRACK0+i);
        
        int i_with_scrolling = i+m_offset;
        while(i_with_scrolling < 0) i_with_scrolling += m_index_avail_tracks.size();
        while(i_with_scrolling >=(int)m_index_avail_tracks.size() )
            i_with_scrolling -= m_index_avail_tracks.size();
        // We can't use simply % here, since e.g. 4 % 2 = 2 (probably because of
        // the unsigned involved).
        int indx = m_index_avail_tracks[ i_with_scrolling];
        if(indx>=0)
        {
            const Track *track = track_manager->getTrack(indx);
            widget_manager->setWgtText(WTOK_TRACK0+i, track->getName());
        }
        else
        {
            const std::vector<std::string>& g=track_manager->getAllGroups();
            widget_manager->setWgtText(WTOK_TRACK0+i, g[-indx-1]);
        }
    }   // for i
    m_current_track = -1;  // force new display of tracks
}   // updateScrollPosition

//-----------------------------------------------------------------------------
void TrackSel::switchGroup()
{
    m_index_avail_tracks.clear();
    bool is_battle_mode = RaceManager::isBattleMode(race_manager->getMinorMode());
    bool group_available = is_battle_mode
         ? track_manager->getArenasInGroup(user_config->m_track_group).size()>0 
         : track_manager->getTracksInGroup(user_config->m_track_group).size()>0;
    if(!group_available)
        user_config->m_track_group = "standard";

    const std::vector<int> &tracks = is_battle_mode
        ? track_manager->getArenasInGroup(user_config->m_track_group) 
        : track_manager->getTracksInGroup(user_config->m_track_group);

    for(unsigned int i=0; i<tracks.size(); i++)
    {
        if(!unlock_manager->isLocked(track_manager->getTrack(tracks[i])->getIdent()))
        {
            m_index_avail_tracks.push_back(tracks[i]);
        }
    }

    // Now add the groups, indicated by a negative number as kart index
    // ----------------------------------------------------------------
    const std::vector<std::string>& groups=track_manager->getAllGroups();
    const int group_size = (int)groups.size();
    for(int i =0; i<group_size; i++)
    {
        // Only add groups other than the current one
        if(groups[i]==user_config->m_track_group) continue;

        // Check if there are any tracks available in this group - i.e. not only locked
        // tracks, and not only non-arena if arena mode (and vice versa).
        const std::vector<int> &tracks_in_group = is_battle_mode
            ? track_manager->getArenasInGroup(groups[i])
            : track_manager->getTracksInGroup(groups[i]);
        bool ignore_group=true;
        for(unsigned int j=0; j<tracks_in_group.size(); j++)
        {
            const Track *track = track_manager->getTrack(tracks_in_group[j]);
            // Locked tracks are not available
            if(unlock_manager->isLocked(track->getIdent())) continue;
            // Tracks of a different type are not available
            ignore_group = is_battle_mode != track->isArena();
            if(!ignore_group) break;
        }

        if(!ignore_group) 
            m_index_avail_tracks.push_back(-i-1);
    }
    if(m_index_avail_tracks.size()>=m_max_entries) 
    {
        m_offset          = 0;
        widget_manager->showWgtRect(WTOK_DOWN);
        widget_manager->showWgtText(WTOK_DOWN);
        widget_manager->showWgtRect(WTOK_UP);
        widget_manager->showWgtText(WTOK_UP);
    }
    else
    {
        // Less entries than maximum -> set m_offset to a negative number, so
        // that the actual existing entries are displayed 
        m_offset          = - (int)(1+m_max_entries-m_index_avail_tracks.size())/2;
        widget_manager->hideWgtRect(WTOK_DOWN);
        widget_manager->hideWgtText(WTOK_DOWN);
        widget_manager->hideWgtRect(WTOK_UP);
        widget_manager->hideWgtText(WTOK_UP);
    }
}   // switchGroup

//-----------------------------------------------------------------------------
void TrackSel::displayImages(int selected_track)
{
    if( m_current_track == selected_track) return;
    m_current_track = selected_track;
    if(selected_track<0)
    {
        widget_manager->hideWgtTexture(WTOK_IMG0);
        widget_manager->hideWgtTexture(WTOK_IMG1);
        widget_manager->hideWgtRect(WTOK_IMG0);
        widget_manager->hideWgtRect(WTOK_IMG1);
        widget_manager->hideWgtBorder(WTOK_IMG0);
        widget_manager->hideWgtBorder(WTOK_IMG1);
        widget_manager->hideWgtRect(WTOK_AUTHOR);
        widget_manager->hideWgtText(WTOK_AUTHOR);
#ifdef XODK
        widget_manager->hideWgtText(WTOK_AUTHOR2);
        widget_manager->hideWgtText(WTOK_AUTHOR3);
#endif
        return;
    }
    
    // Now we have to display new images
    // ---------------------------------
    widget_manager->showWgtBorder(WTOK_IMG0);
    widget_manager->showWgtBorder(WTOK_IMG1);
    widget_manager->showWgtRect(WTOK_AUTHOR);
    widget_manager->showWgtText(WTOK_AUTHOR);
#ifdef XODK
    widget_manager->showWgtText(WTOK_AUTHOR2);
    widget_manager->showWgtText(WTOK_AUTHOR3);
#endif

    widget_manager->hideWgtRect(WTOK_AUTHOR);
    
    const Track* TRACK = track_manager->getTrack(selected_track);
    bool isAvailable = !unlock_manager->isLocked(TRACK->getIdent());

    if( isAvailable )
    {

        const std::string& description = TRACK->getDescription();
        if(description!="")
        {
#ifdef XODK
            setCredits(TRACK->getDescription());
#else
            widget_manager->setWgtText( WTOK_AUTHOR, TRACK->getDescription() );
#endif
            widget_manager->hideWgtRect(WTOK_AUTHOR);
        }
        else
        {
            std::ostringstream designedby;
            designedby<<"Designed by "<<TRACK->getDesigner();
#ifdef XODK
            setCredits(designedby.str());
#else
            widget_manager->setWgtText( WTOK_AUTHOR, designedby.str() );
#endif
        }
        const std::string& screenshot = TRACK->getScreenshotFile();
        const std::string& topview    = TRACK->getTopviewFile();

        if( !screenshot.empty() && !topview.empty() )
        {
            widget_manager->setWgtColor( WTOK_IMG0, WGT_WHITE);
            widget_manager->showWgtRect( WTOK_IMG0 );
            widget_manager->setWgtTexture( WTOK_IMG0, screenshot.c_str() );
            widget_manager->showWgtTexture( WTOK_IMG0 );
            widget_manager->hideWgtTrack( WTOK_IMG0 );

            widget_manager->setWgtColor( WTOK_IMG1, WGT_WHITE);
            widget_manager->showWgtRect( WTOK_IMG1 );
            widget_manager->setWgtTexture( WTOK_IMG1, topview.c_str() );
            widget_manager->showWgtTexture( WTOK_IMG1 );
            widget_manager->hideWgtTrack( WTOK_IMG1 );
        }
        else if( topview.empty() )
        {
            widget_manager->setWgtColor( WTOK_IMG0, WGT_WHITE);
            widget_manager->showWgtRect( WTOK_IMG0 );
            widget_manager->setWgtTexture( WTOK_IMG0, screenshot.c_str() );
            widget_manager->showWgtTexture( WTOK_IMG0 );
            widget_manager->hideWgtTrack( WTOK_IMG0 );

            widget_manager->hideWgtRect( WTOK_IMG1 );
            widget_manager->hideWgtTexture( WTOK_IMG1 );
            widget_manager->setWgtTrackNum( WTOK_IMG1, selected_track );
            widget_manager->showWgtTrack( WTOK_IMG1 );
        }
        else if( screenshot.empty() )
        {
            widget_manager->hideWgtRect( WTOK_IMG0 );
            widget_manager->hideWgtTexture( WTOK_IMG0 );
            widget_manager->setWgtTrackNum( WTOK_IMG0, selected_track );
            widget_manager->showWgtTrack( WTOK_IMG0 );

            widget_manager->setWgtColor( WTOK_IMG1, WGT_WHITE);
            widget_manager->showWgtRect( WTOK_IMG1 );
            widget_manager->setWgtTexture( WTOK_IMG1, topview.c_str() );
            widget_manager->showWgtTexture( WTOK_IMG1 );
            widget_manager->hideWgtTrack( WTOK_IMG1 );
        }
        else //if( screenshot.empty() && topview.empty() )
        {
            widget_manager->hideWgtRect( WTOK_IMG0 );
            widget_manager->hideWgtTexture( WTOK_IMG0 );
            widget_manager->setWgtTrackNum( WTOK_IMG0, selected_track );
            widget_manager->showWgtTrack( WTOK_IMG0 );

            widget_manager->hideWgtRect( WTOK_IMG1 );
            widget_manager->hideWgtTexture( WTOK_IMG1 );
            widget_manager->hideWgtTrack( WTOK_IMG1 );
        }
    }   // isAvailable
}   // displayImages

//-----------------------------------------------------------------------------
void TrackSel::update(float dt)
{
    int indx = widget_manager->getSelectedWgt() - WTOK_TRACK0;
    if(indx<0 || indx >= (int)m_max_entries) 
    {
        widget_manager->update(dt);
        return;
    }

    indx = m_offset + indx;
    // Don't use modulo here, otherwise (one extreme short lists, e.g. 1 track,
    // 1 group, the track is selected when hovering over invisible menu entries.
    // While is necessary, e.g. with two tracks index can be 4, i.e. the
    // subtraction must be done more than once.
    while(indx< 0                               ) indx += m_index_avail_tracks.size();
    while(indx>=(int)m_index_avail_tracks.size()) indx -= m_index_avail_tracks.size();
    if(indx<0 || indx >= (int)m_index_avail_tracks.size()) 
    {
        widget_manager->update(dt);
        return;
    }
    displayImages(m_index_avail_tracks[indx]);
    widget_manager->update(dt);
}   // update

//-----------------------------------------------------------------------------
void TrackSel::select()
{
    const int CLICKED_TOKEN = widget_manager->getSelectedWgt();
    if(CLICKED_TOKEN==WTOK_UP)
    {
        m_offset--;
        if(m_offset < 0) m_offset = (int)m_index_avail_tracks.size() - 1;
        updateScrollPosition();
        return;
    }
    if(CLICKED_TOKEN==WTOK_DOWN)
    {
        m_offset++;
        if(m_offset >=(int)m_index_avail_tracks.size()) m_offset = 0;
        updateScrollPosition();
        return;
    }
    unsigned int track_number = CLICKED_TOKEN - WTOK_TRACK0;
    if(track_number<0 || track_number >= m_max_entries)
    {
        return;   // not clicked on a track, ignore
    }
    track_number = (track_number+m_offset) % (int)m_index_avail_tracks.size();
    int indx     = m_index_avail_tracks[track_number];
    if(indx<0)   // group selected
    {
        user_config->m_track_group = track_manager->getAllGroups()[-indx-1];
        switchGroup();
        // forces redraw of the model, otherwise (if m_current_kart=0) the new
        // model would not be displayed.
        //m_current_kart = -1;
        updateScrollPosition();
        return;
    }

    const Track* TRACK = track_manager->getTrack(m_index_avail_tracks[track_number]);
    // Only save the last track if it's not in battle mode.
    if(!RaceManager::isBattleMode(race_manager->getMinorMode()))
        user_config->m_last_track = TRACK->getIdent();
    bool isAvailable = !unlock_manager->isLocked(TRACK->getIdent());

    if( isAvailable )
    {
        race_manager->setTrack(TRACK->getIdent());
        menu_manager->pushMenu(MENUID_RACE_OPTIONS);
    }

    else
    {
        widget_manager->showWgtText( CLICKED_TOKEN );
        widget_manager->setWgtTextColor( CLICKED_TOKEN, WGT_TRANS_GRAY);
        widget_manager->setWgtColor( CLICKED_TOKEN, WGT_TRANS_GRAY);
    }
}   // select

// ----------------------------------------------------------------------------

void TrackSel::handle(GameAction action, int value)
{
#ifdef XODK
    // The list only moves up and down, its centre entry always the selected one (the user's choice): left and right
    // do nothing here (upstream moved the selection off the list, to the pictures or the arrows, and up/down then
    // scrolled the list under a selection that stayed off centre).
    if(action==GA_CURSOR_LEFT || action==GA_CURSOR_RIGHT) return;
    if((action==GA_CURSOR_UP || action==GA_CURSOR_DOWN) && widget_manager->getSelectedWgt()!=WTOK_TRACK0+(int)(m_max_entries-1)/2)
    {
        const int previous = widget_manager->getSelectedWgt();
        widget_manager->setSelectedWgt(WTOK_TRACK0+(int)(m_max_entries-1)/2);
        if(previous!=WidgetManager::WGT_NONE) widget_manager->darkenWgtColor(previous);
        widget_manager->lightenWgtColor(WTOK_TRACK0+(int)(m_max_entries-1)/2);
    }
#endif
    // Forward keypresses to basegui
    if(value) return BaseGUI::handle(action, value);

    if(action==GA_CURSOR_UP)
    {
        m_offset--;
        if(m_offset < 0) m_offset = (int)m_index_avail_tracks.size() - 1;
        updateScrollPosition();
        return;

    }   // if cursor up
    if(action ==GA_CURSOR_DOWN)
    {
        m_offset++;
        if(m_offset >= (int)m_index_avail_tracks.size()) m_offset = 0;
        updateScrollPosition();
        return;
    }   // if cursor down
    BaseGUI::handle(action, value);
}   // handle
/* EOF */

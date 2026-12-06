// SuperTuxKart for XODK: the menu pictures stay in memory only while they can be shown.
//
// STK loads its title screens and menu backgrounds (stk_config.data: two of each, 1024x1024, 1.3 MB each as DXT5)
// with the shared materials at start, and keeps all four for good. The menus show one title screen and one background
// (the Display menu's "Next background" picks the pair), and a race shows none. On the Xbox the pair not picked is
// freed, and the picked pair is freed while a race loads and runs, then loaded again when the menus draw. PORT_NOTES.md,
// "The menu pictures".

#ifndef HEADER_XODK_MENU_PICTURES_HPP
#define HEADER_XODK_MENU_PICTURES_HPP

#ifdef XODK

namespace XboxMenuPictures
{
    /** Loads the picked title screen and background, if they were freed, and frees the others. */
    void keepPicked();
    /** Whether the picked pair is loaded (the menus draw it; when not, keepPicked first). */
    bool pickedLoaded();
    /** Frees every menu picture (World::init, before the track loads). */
    void freeAll();
}

#endif
#endif

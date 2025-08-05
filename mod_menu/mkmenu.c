/*
 * ion/mod_menu/mkmenu.c
 *
 * Copyright (c) Tuomo Valkonen 1999-2007.
 *
 * See the included file LICENSE for details.
 */

#include <limits.h>
#include <string.h>
#include <ioncore/common.h>
#include <ioncore/pointer.h>
#include <ioncore/stacking.h>
#include <ioncore/grab.h>
#include <libextl/extl.h>
#include <ioncore/xwindow.h>
#include "menu.h"
#include "mkmenu.h"


/*--lowlevel routine not to be called by the user--EXTL_DOC
 * Display a menu inside multiplexer. The \var{handler} parameter
 * is a function that gets the selected menu entry as argument and
 * should call it with proper parameters. The table \var{tab} is a
 * list of menu entries of the form \code{\{name = ???, [ submenu_fn = ??? ]\}}.
 * The function \var{submenu_fn} return a similar submenu definition
 * when called.
 *
 * Do not use this function directly. Use  \fnref{mod_menu.menu} and
 * \fnref{mod_menu.bigmenu}.
 */
EXTL_EXPORT
WMenu *mod_menu_do_menu(WMPlex *mplex, ExtlFn handler, ExtlTab tab,
                        ExtlTab param)
{
    char* tmps;
    WMenuCreateParams fnp;
    WMPlexAttachParams par=MPLEXATTACHPARAMS_INIT;
    fnp.handler=handler;
    fnp.tab=tab;
    fnp.pmenu_mode=FALSE;
    fnp.submenu_mode=FALSE;
    fnp.submenu_pos = 0;
    fnp.big_mode=extl_table_is_bool_set(param, "big");
    fnp.initial=0;
    extl_table_gets_i(param, "initial", &(fnp.initial));
    fnp.refg.w=0;
    fnp.refg.h=0;

    if (extl_table_gets_s(param, "submenu", &tmps)) {
        fnp.submenu_pos = (0 == strcmp(tmps, "side"));
    }

    /* menu.c:menu_firstfit() interprets these as follows:
     *  >= 0 => a pointer position to use as reference for the placement
     *          the menu's position will be such that the pointer is slightly
     *          outside (by menu.c:POINTER_OFFSET pixels) the menu
     *  x < 0  => the center of the menu should be at width*(-x-1)/128
     *  y < 0  => the center of the menu should be at height*(-x-1)/128
     *            The menu position will be adjusted so that the full menu
     *            is inside the viewing bounds.
     */
    if (extl_table_gets_s(param, "position", &tmps)) {
        // When a position is supplied, the menu is placed relative to the screen
        // like a P-menu.
        mplex = &(region_screen_of((WRegion*)mplex)->mplex);

        fnp.refg.x=-65; // default to centered if there is any "position" parameter
        fnp.refg.y=-65; // This means every unrecognized word reads as "centered"

        if (strstr(tmps, "pointer")) {
            WRootWin *rootwin=region_rootwin_of((WRegion*)mplex);
            xwindow_pointer_pos(WROOTWIN_ROOT(rootwin), &fnp.refg.x, &fnp.refg.y);
        }
        if (strstr(tmps, "north")) {
            fnp.refg.y = -1;
        }
        if (strstr(tmps, "east")) {
            fnp.refg.x = -129;
        }
        if (strstr(tmps, "south")) {
            fnp.refg.y = -129;
        }
        if (strstr(tmps, "west")) {
            fnp.refg.x = -1;
        }
    } else {
        // If there is no "position" parameter, use the old behavior: 
        //    bottom-left of the parent window (NOT the screen)
        fnp.refg.x=-1;
        fnp.refg.y=-129;
    }

    par.flags=(MPLEX_ATTACH_SWITCHTO|
               MPLEX_ATTACH_LEVEL|
               MPLEX_ATTACH_UNNUMBERED|
               MPLEX_ATTACH_SIZEPOLICY);
    extl_table_gets_sizepolicy(param, &par.szplcy, SIZEPOLICY_FULL_BOUNDS);
    par.level=STACKING_LEVEL_MODAL1+1;

    return (WMenu*)mplex_do_attach_new(mplex, &par,
                                       (WRegionCreateFn*)create_menu,
                                       (void*)&fnp);
}


/*--lowlevel routine not to be called by the user--EXTL_DOC
 * Display a pop-up menu inside window \var{where}. This function
 * can only be called from a mouse/pointing device button press handler
 * and the menu will be placed below the point where the press occured.
 * The \var{handler} and \var{tab} parameters are similar to those of
 * \fnref{menu_menu}.
 *
 * Do not use this function directly. Use \fnref{mod_menu.pmenu}.
 */
EXTL_EXPORT
WMenu *mod_menu_do_pmenu(WWindow *where, ExtlFn handler, ExtlTab tab)
{
    WScreen *scr;
    WMenuCreateParams fnp;
    XEvent *ev=ioncore_current_pointer_event();
    WMenu *menu;
    WFitParams fp;

    if(ev==NULL || ev->type!=ButtonPress)
        return NULL;

    scr=region_screen_of((WRegion*)where);

    if(scr==NULL)
        return NULL;

    fnp.handler=handler;
    fnp.tab=tab;
    fnp.pmenu_mode=TRUE;
    fnp.big_mode=FALSE;
    fnp.submenu_mode=FALSE;
    fnp.initial=0;
    fnp.refg.x=ev->xbutton.x_root-REGION_GEOM(scr).x;
    fnp.refg.y=ev->xbutton.y_root-REGION_GEOM(scr).y;
    fnp.refg.w=0;
    fnp.refg.h=0;

    fp.mode=REGION_FIT_BOUNDS;
    fp.g.x=REGION_GEOM(where).x;
    fp.g.y=REGION_GEOM(where).y;
    fp.g.w=REGION_GEOM(where).w;
    fp.g.h=REGION_GEOM(where).h;

    menu=create_menu((WWindow*)scr, &fp, &fnp);

    if(menu==NULL)
        return NULL;

    region_restack((WRegion*)menu, None, Above);

    if(!ioncore_set_drag_handlers((WRegion*)menu,
                            NULL,
                            (WMotionHandler*)menu_motion,
                            (WButtonHandler*)menu_release,
                            NULL,
                            (GrabKilledHandler*)menu_cancel)){
        destroy_obj((Obj*)menu);
        return NULL;
    }

    region_map((WRegion*)menu);

    return menu;
}


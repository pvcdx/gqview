/*
 * GQview
 * (C) 2006 John Ellis
 *
 * Author: John Ellis
 *
 * This software is released under the GNU General Public License (GNU GPL).
 * Please read the included file COPYING for more information.
 * This software comes with no warranty of any kind, use at your own risk!
 */

#ifndef COMPARE_H
#define COMPARE_H


/* Shows images next to each other. Both lists have paths, and stay with the caller.
 * list is what to show, when it is only one image the next one is added.
 * pool is what can be stepped through, NULL to use list.
 */
void compare_window_new(GList *list, GList *pool);

void compare_maint_removed(const gchar *path);
void compare_maint_renamed(const gchar *source, const gchar *dest);


#endif

/*
 * GQview
 * (C) 2004 John Ellis
 *
 * Author: John Ellis
 *
 * This software is released under the GNU General Public License (GNU GPL).
 * Please read the included file COPYING for more information.
 * This software comes with no warranty of any kind, use at your own risk!
 */


#ifndef MENU_H
#define MENU_H


/* where the keys of the main window are, see gtk_accel_map_lookup_entry() */
#define MENU_ACTION_PATH "<Actions>/MenuActions/"

/* shows the key that a main window action has, the user can change these */
void menu_item_last_key_action(GtkWidget *menu, const gchar *name);

gpointer submenu_item_get_data(GtkWidget *menu);

/* action_keys: show the keys of the main window, or else the fixed ones other windows have */
GtkWidget *submenu_add_edit(GtkWidget *menu, GtkWidget **menu_item, GCallback func, gpointer data,
			    gint action_keys);

gchar *sort_type_get_text(SortType method);
GtkWidget *submenu_add_sort(GtkWidget *menu, GCallback func, gpointer data,
			    gint include_none, gint include_path,
			    gint show_current, SortType type);

gchar *alter_type_get_text(AlterType type);
GtkWidget *submenu_add_alter(GtkWidget *menu, GCallback func, gpointer data, gint action_keys);


#endif

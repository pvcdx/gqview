/*
 * (SLIK) SimpLIstic sKin functions
 * (C) 2004 John Ellis
 *
 * Author: John Ellis
 *
 * This software is released under the GNU General Public License (GNU GPL).
 * Please read the included file COPYING for more information.
 * This software comes with no warranty of any kind, use at your own risk!
 */


#ifndef UI_MENU_H
#define UI_MENU_H


GtkWidget *menu_item_add(GtkWidget *menu, const gchar *label,
			 GCallback func, gpointer data);
GtkWidget *menu_item_add_stock(GtkWidget *menu, const gchar *label, const gchar *stock_id,
			       GCallback func, gpointer data);
GtkWidget *menu_item_add_sensitive(GtkWidget *menu, const gchar *label, gint sensitive,
				   GCallback func, gpointer data);
GtkWidget *menu_item_add_stock_sensitive(GtkWidget *menu, const gchar *label, const gchar *stock_id, gint sensitive,
					 GCallback func, gpointer data);
GtkWidget *menu_item_add_check(GtkWidget *menu, const gchar *label, gint active,
			       GCallback func, gpointer data);
GtkWidget *menu_item_add_radio(GtkWidget *menu, GtkWidget *parent,
			       const gchar *label, gint active,
			       GCallback func, gpointer data);
void menu_item_add_divider(GtkWidget *menu);

/* Shows a key next to the item that was added last. This is only for display,
 * what the key does is up to the window.
 */
void menu_item_last_key(GtkWidget *menu, guint key, GdkModifierType mods);

/* use to avoid mnemonics, for example filenames */
GtkWidget *menu_item_add_simple(GtkWidget *menu, const gchar *label,
                                GCallback func, gpointer data);

GtkWidget *popup_menu_short_lived(void);

/* Pop up a menu for the current event. Mouse events place it at the pointer,
 * as does a drop (which has no usable event); widget is the one it belongs to.
 */
void popup_menu_at_pointer(GtkWidget *menu, GtkWidget *widget);
/* for keyboard use: below widget, or at its top left corner when inside is set */
void popup_menu_at_widget(GtkWidget *menu, GtkWidget *widget, gint inside);
/* for keyboard use: below a tree view cell, tpath may be NULL */
void popup_menu_at_cell(GtkWidget *menu, GtkTreeView *view, GtkTreePath *tpath, gint column);

/* clamp a menu's position to within the screen
 * if menu will attempt to stay out of region y to y+height
 */
gint popup_menu_position_clamp(GtkMenu *menu, gint *x, gint *y, gint height);


#endif


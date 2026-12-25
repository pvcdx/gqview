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

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif
#include "intl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <gtk/gtk.h>
#include "gtk3compat.h"

#include "ui_menu.h"


/*
 *-----------------------------------------------------------------------------
 * menu items
 *-----------------------------------------------------------------------------
 */ 

static void menu_item_finish(GtkWidget *menu, GtkWidget *item, GCallback func, gpointer data)
{
	if (func) g_signal_connect(G_OBJECT(item), "activate", func, data);
	gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
	gtk_widget_show(item);
}

GtkWidget *menu_item_add(GtkWidget *menu, const gchar *label,
			 GCallback func, gpointer data)
{
	GtkWidget *item;

	item = gtk_menu_item_new_with_mnemonic(label);
	menu_item_finish(menu, item, func, data);

	return item;
}

GtkWidget *menu_item_add_stock(GtkWidget *menu, const gchar *label, const gchar *stock_id,
			       GCallback func, gpointer data)
{
	GtkWidget *item;

	/* GTK3 menus don't show item icons by default; GtkImageMenuItem is deprecated. */
	(void)stock_id;
	item = gtk_menu_item_new_with_mnemonic(label);
	menu_item_finish(menu, item, func, data);

	return item;
}

GtkWidget *menu_item_add_sensitive(GtkWidget *menu, const gchar *label, gint sensitive,
				   GCallback func, gpointer data)
{
	GtkWidget *item;

	item = menu_item_add(menu, label, func, data);
	gtk_widget_set_sensitive(item, sensitive);

	return item;
}

GtkWidget *menu_item_add_stock_sensitive(GtkWidget *menu, const gchar *label, const gchar *stock_id, gint sensitive,
					 GCallback func, gpointer data)
{
	GtkWidget *item;

	item = menu_item_add_stock(menu, label, stock_id, func, data);
	gtk_widget_set_sensitive(item, sensitive);
	
	return item;
}

GtkWidget *menu_item_add_check(GtkWidget *menu, const gchar *label, gint active,
			       GCallback func, gpointer data)
{
	GtkWidget *item;

	item = gtk_check_menu_item_new_with_mnemonic(label);
	gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), active);
	menu_item_finish(menu, item, func, data);

	return item;
}

GtkWidget *menu_item_add_radio(GtkWidget *menu, GtkWidget *parent,
			       const gchar *label, gint active,
			       GCallback func, gpointer data)
{
	GtkWidget *item;
	GSList *group = NULL;

	if (parent) group = gtk_radio_menu_item_get_group(GTK_RADIO_MENU_ITEM(parent));

	item = gtk_radio_menu_item_new_with_mnemonic(group, label);
	if (active) gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), active);
	menu_item_finish(menu, item, func, data);

	return item;
}

void menu_item_add_divider(GtkWidget *menu)
{
	GtkWidget *item = gtk_separator_menu_item_new();

	gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
	gtk_widget_show(item);
}

void menu_item_last_key(GtkWidget *menu, guint key, GdkModifierType mods)
{
	GList *list;
	GList *last;
	GtkWidget *label;

	if (!key) return;

	list = gtk_container_get_children(GTK_CONTAINER(menu));
	last = g_list_last(list);
	label = (last) ? gtk_bin_get_child(GTK_BIN(last->data)) : NULL;
	g_list_free(list);

	if (label && GTK_IS_ACCEL_LABEL(label)) gtk_accel_label_set_accel(GTK_ACCEL_LABEL(label), key, mods);
}

GtkWidget *menu_item_add_simple(GtkWidget *menu, const gchar *label,
				GCallback func, gpointer data)
{
	GtkWidget *item = gtk_menu_item_new_with_label(label);
	menu_item_finish(menu, item, func, data);

	return item;
}

/*
 *-----------------------------------------------------------------------------
 * popup menus
 *-----------------------------------------------------------------------------
 */ 

static void popup_menu_short_lived_cb(GtkWidget *widget, gpointer data)
{
	/* destroy the menu */
	g_object_unref(G_OBJECT(data));
}

GtkWidget *popup_menu_short_lived(void)
{
	GtkWidget *menu;

	menu = gtk_menu_new();

	/* take ownership of menu */
#ifdef GTK_OBJECT_FLOATING
	/* GTK+ < 2.10 */
	g_object_ref(G_OBJECT(menu));
	g_object_ref_sink(G_OBJECT(menu));
#else
	/* GTK+ >= 2.10 */
	g_object_ref_sink(G_OBJECT(menu));
#endif

	g_signal_connect(G_OBJECT(menu), "selection_done",
			 G_CALLBACK(popup_menu_short_lived_cb), menu);
	return menu;
}

gint popup_menu_position_clamp(GtkMenu *menu, gint *x, gint *y, gint height)
{
	gint adjusted = FALSE;
	gint w, h;
	gint xw, xh;
	GtkRequisition requisition;

	gtk_widget_get_preferred_size(GTK_WIDGET(menu), NULL, &requisition);
	w = requisition.width;
	h = requisition.height;
	xw = gq_screen_width();
	xh = gq_screen_height();

	if (*x + w > xw)
		{
		*x = xw - w;
		adjusted = TRUE;
		}
	if (*y + h > xh)
		{
		if (height)
			{
			*y = MAX(0, *y - h - height);
			}
		else
			{
			*y = xh - h;
			}
		adjusted = TRUE;
		};

	if (*x < 0)
		{
		*x = 0;
		adjusted = TRUE;
		}
	if (*y < 0)
		{
		*y = 0;
		adjusted = TRUE;
		}

	return adjusted;
}

void popup_menu_at_pointer(GtkWidget *menu, GtkWidget *widget)
{
	GdkEvent *event;
	GdkEventType type = GDK_NOTHING;
	GdkWindow *window;
	GdkRectangle rect;

	event = gtk_get_current_event();
	if (event)
		{
		type = event->type;
		gdk_event_free(event);
		}

	window = (widget) ? gtk_widget_get_window(widget) : NULL;
	if (!window || type == GDK_BUTTON_PRESS || type == GDK_BUTTON_RELEASE)
		{
		gtk_menu_popup_at_pointer(GTK_MENU(menu), NULL);
		return;
		}

	/* GTK wants an event to find the pointer, without one look for it here */
	gq_window_get_pointer(window, &rect.x, &rect.y, NULL);
	rect.width = rect.height = 1;
	gtk_menu_popup_at_rect(GTK_MENU(menu), window, &rect,
			       GDK_GRAVITY_SOUTH_EAST, GDK_GRAVITY_NORTH_WEST, NULL);
}

void popup_menu_at_widget(GtkWidget *menu, GtkWidget *widget, gint inside)
{
	gtk_menu_popup_at_widget(GTK_MENU(menu), widget,
				 (inside) ? GDK_GRAVITY_NORTH_WEST : GDK_GRAVITY_SOUTH_WEST,
				 GDK_GRAVITY_NORTH_WEST, NULL);
}

void popup_menu_at_cell(GtkWidget *menu, GtkTreeView *view, GtkTreePath *tpath, gint column)
{
	GtkTreeViewColumn *tv_column;
	GdkRectangle rect;
	GdkRectangle visible;

	tv_column = gtk_tree_view_get_column(view, column);
	if (!tpath || !tv_column)
		{
		popup_menu_at_widget(menu, GTK_WIDGET(view), TRUE);
		return;
		}

	gtk_tree_view_get_cell_area(view, tpath, tv_column, &rect);
	gtk_tree_view_convert_bin_window_to_widget_coords(view, rect.x, rect.y, &rect.x, &rect.y);

	/* the row may be scrolled out of sight, keep the menu near the list */
	gtk_tree_view_get_visible_rect(view, &visible);
	rect.width = MIN(rect.width, visible.width);
	rect.x = CLAMP(rect.x, 0, MAX(0, visible.width - rect.width));
	rect.y = CLAMP(rect.y, 0, MAX(0, visible.height - rect.height));

	gtk_menu_popup_at_rect(GTK_MENU(menu), gtk_widget_get_window(GTK_WIDGET(view)), &rect,
			       GDK_GRAVITY_SOUTH_WEST, GDK_GRAVITY_NORTH_WEST, NULL);
}

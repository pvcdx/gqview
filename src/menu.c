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


#include "gqview.h"
#include "menu.h"

#include "cache_maint.h"
#include "collect.h"
#include "collect-dlg.h"
#include "dupe.h"
#include "filelist.h"
#include "img-view.h"
#include "preferences.h"
#include "slideshow.h"
#include "utilops.h"
#include "ui_fileops.h"
#include "ui_tabcomp.h"
#include "ui_menu.h"

/*
 *-----------------------------------------------------------------------------
 * menu utils
 *-----------------------------------------------------------------------------
 */ 

void menu_item_last_key_action(GtkWidget *menu, const gchar *name)
{
	GtkAccelKey key;
	gchar *path;

	path = g_strconcat(MENU_ACTION_PATH, name, NULL);
	if (gtk_accel_map_lookup_entry(path, &key)) menu_item_last_key(menu, key.accel_key, key.accel_mods);
	g_free(path);
}

gpointer submenu_item_get_data(GtkWidget *menu)
{
	if (!gtk_widget_get_parent(menu) || !GTK_IS_MENU(gtk_widget_get_parent(menu))) return NULL;

	return g_object_get_data(G_OBJECT(gtk_widget_get_parent(menu)), "submenu_data");
}

/*
 *-----------------------------------------------------------------------------
 * edit menu
 *-----------------------------------------------------------------------------
 */ 

static void add_edit_items(GtkWidget *menu, GCallback func, gint action_keys)
{
	gint i;
	for (i = 0; i < GQVIEW_EDITOR_SLOTS; i++)
		{
		if (editor_command[i] && strlen(editor_command[i]) > 0)
			{
			gchar *text;
			if (editor_name[i] && strlen(editor_name[i]) > 0)
				text = g_strdup_printf(_("in %s..."), editor_name[i]);
			else
				text = g_strdup(_("in (unknown)..."));
			menu_item_add_simple(menu, text, func, GINT_TO_POINTER(i));
			g_free(text);

			if (action_keys)
				{
				gchar *name = g_strdup_printf("Editor%d", i);
				menu_item_last_key_action(menu, name);
				g_free(name);
				}
			else
				{
				/* the tenth is on 0 */
				menu_item_last_key(menu, '0' + (i + 1) % 10, GDK_CONTROL_MASK);
				}
			}
		}
}

GtkWidget *submenu_add_edit(GtkWidget *menu, GtkWidget **menu_item, GCallback func, gpointer data,
			    gint action_keys)
{
	GtkWidget *item;
	GtkWidget *submenu;

	item = menu_item_add(menu, _("_Edit"), NULL, NULL);

	submenu = gtk_menu_new();
	g_object_set_data(G_OBJECT(submenu), "submenu_data", data);
	add_edit_items(submenu, func, action_keys);

	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), submenu);

	if (menu_item) *menu_item = item;

	return submenu;
}

/*
 *-----------------------------------------------------------------------------
 * sorting
 *-----------------------------------------------------------------------------
 */

gchar *sort_type_get_text(SortType method)
{
	switch (method)
		{
		case SORT_SIZE:
			return _("Sort by size");
			break;
		case SORT_TIME:
			return _("Sort by date");
			break;
		case SORT_NONE:
			return _("Unsorted");
			break;
		case SORT_PATH:
			return _("Sort by path");
			break;
		case SORT_NUMBER:
			return _("Sort by number");
			break;
		case SORT_NAME:
		default:
			return _("Sort by name");
			break;
		}

	return "";
}

static GtkWidget *submenu_add_sort_item(GtkWidget *menu, GtkWidget *parent,
					GCallback func, SortType type,
					gint show_current, SortType show_type)
{
	GtkWidget *item;

	if (show_current)
		{
		item = menu_item_add_radio(menu, parent,
					   sort_type_get_text(type), (type == show_type),
					   func, GINT_TO_POINTER((gint)type));
		}
	else
		{
		item = menu_item_add(menu, sort_type_get_text(type),
				     func, GINT_TO_POINTER((gint)type));
		}

	return item;
}

GtkWidget *submenu_add_sort(GtkWidget *menu, GCallback func, gpointer data,
			    gint include_none, gint include_path,
			    gint show_current, SortType type)
{
	GtkWidget *submenu;
	GtkWidget *parent;

	submenu = gtk_menu_new();
	g_object_set_data(G_OBJECT(submenu), "submenu_data", data);

	/* with menu it is for a collection window, that has keys to sort */
	parent = submenu_add_sort_item(submenu, NULL, func, SORT_NAME, show_current, type);
	if (menu) menu_item_last_key(submenu, 'N', 0);
#ifdef HAVE_STRVERSCMP
	submenu_add_sort_item(submenu, parent, func, SORT_NUMBER, show_current, type);
	if (menu) menu_item_last_key(submenu, 'I', 0);
#endif
	submenu_add_sort_item(submenu, parent, func, SORT_TIME, show_current, type);
	if (menu) menu_item_last_key(submenu, 'D', 0);
	submenu_add_sort_item(submenu, parent, func, SORT_SIZE, show_current, type);
	if (menu) menu_item_last_key(submenu, 'B', 0);
	if (include_path) submenu_add_sort_item(submenu, parent, func, SORT_PATH, show_current, type);
	if (menu && include_path) menu_item_last_key(submenu, 'P', 0);
	if (include_none) submenu_add_sort_item(submenu, parent, func, SORT_NONE, show_current, type);

	if (menu)
		{
		GtkWidget *item;

		item = menu_item_add(menu, _("Sort"), NULL, NULL);
		gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), submenu);
		return item;
		}

	return submenu;
}

/*
 *-----------------------------------------------------------------------------
 * altering
 *-----------------------------------------------------------------------------
 */

gchar *alter_type_get_text(AlterType type)
{
	switch (type)
		{
		case ALTER_ROTATE_90:
			return _("_Rotate clockwise");
			break;
		case ALTER_ROTATE_90_CC:
			return _("Rotate _counterclockwise");
			break;
		case ALTER_ROTATE_180:
			return _("Rotate _180");
			break;
		case ALTER_MIRROR:
			return _("_Mirror");
			break;
		case ALTER_FLIP:
			return _("_Flip");
			break;
		case ALTER_DESATURATE:
			return _("_Grayscale");
			break;
		default:
			break;
		}

	return "";
}

static void submenu_add_alter_item(GtkWidget *menu, GCallback func, AlterType type,
				   gint action_keys, const gchar *action, guint key, GdkModifierType mods)
{
	menu_item_add(menu, alter_type_get_text(type), func, GINT_TO_POINTER((gint)type));

	if (action_keys)
		{
		menu_item_last_key_action(menu, action);
		}
	else
		{
		menu_item_last_key(menu, key, mods);
		}
}

GtkWidget *submenu_add_alter(GtkWidget *menu, GCallback func, gpointer data, gint action_keys)
{
	GtkWidget *submenu;
	GtkWidget *item;

	submenu = gtk_menu_new();
	g_object_set_data(G_OBJECT(submenu), "submenu_data", data);

	submenu_add_alter_item(submenu, func, ALTER_ROTATE_90, action_keys, "RotateCW", ']', 0);
	submenu_add_alter_item(submenu, func, ALTER_ROTATE_90_CC, action_keys, "RotateCCW", '[', 0);
	submenu_add_alter_item(submenu, func, ALTER_ROTATE_180, action_keys, "Rotate180", 'R', GDK_SHIFT_MASK);
	submenu_add_alter_item(submenu, func, ALTER_MIRROR, action_keys, "Mirror", 'M', GDK_SHIFT_MASK);
	submenu_add_alter_item(submenu, func, ALTER_FLIP, action_keys, "Flip", 'F', GDK_SHIFT_MASK);
	submenu_add_alter_item(submenu, func, ALTER_DESATURATE, action_keys, "Grayscale", 'G', GDK_SHIFT_MASK);

	item = menu_item_add(menu, _("_Adjust"), NULL, NULL);
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), submenu);

	return item;
}


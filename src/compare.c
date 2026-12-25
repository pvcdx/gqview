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

#include "gqview.h"
#include "gtk3compat.h"
#include "compare.h"

#include "image.h"
#include "image-overlay.h"
#include "info.h"
#include "layout.h"
#include "layout_image.h"
#include "menu.h"
#include "pixbuf-renderer.h"
#include "pixbuf_util.h"
#include "utilops.h"
#include "ui_fileops.h"
#include "ui_menu.h"
#include "ui_misc.h"

#include <gdk/gdkkeysyms-compat.h>


#define COMPARE_MAX 4

#define COMPARE_WINDOW_DEF_WIDTH 1000
#define COMPARE_WINDOW_DEF_HEIGHT 600


typedef struct _CompareWindow CompareWindow;

typedef struct _ComparePane ComparePane;
struct _ComparePane
{
	CompareWindow *cw;
	gint n;

	ImageWindow *imd;
	GtkWidget *label;

	gint index;		/* position in the list of images */

	/* where to look compared to the others, for when not linked before */
	gdouble x;
	gdouble y;
};

struct _CompareWindow
{
	GtkWidget *window;
	GtkWidget *link_button;

	GList *list;		/* paths that can be stepped through */

	ComparePane pane[COMPARE_MAX];
	gint count;
	gint active;

	gint linked;		/* move and zoom together */
	gint busy;		/* moving the others, ignore what they report */
	gint histogram;
	gint fullscreen;

	/* what all look at, 0.0 to 1.0 of the image size */
	gdouble x;
	gdouble y;
};


static GList *compare_window_list = NULL;


static void compare_pane_label(ComparePane *pane);


/*
 *-----------------------------------------------------------------------------
 * position and zoom
 *-----------------------------------------------------------------------------
 */

/* the middle of what is visible, as a part of the image size */
static gint compare_pane_get_position(ComparePane *pane, gdouble *x, gdouble *y)
{
	PixbufRenderer *pr = PIXBUF_RENDERER(pane->imd->pr);

	if (pr->width < 1 || pr->height < 1) return FALSE;

	*x = ((gdouble)pr->x_scroll + pr->vis_width / 2.0) / pr->width;
	*y = ((gdouble)pr->y_scroll + pr->vis_height / 2.0) / pr->height;
	return TRUE;
}

static void compare_pane_set_position(ComparePane *pane, gdouble x, gdouble y)
{
	PixbufRenderer *pr = PIXBUF_RENDERER(pane->imd->pr);

	image_scroll_to_point(pane->imd,
			      (gint)(CLAMP(x, 0.0, 1.0) * pr->image_width + 0.5),
			      (gint)(CLAMP(y, 0.0, 1.0) * pr->image_height + 0.5), 0.5, 0.5);
}

/* makes the other images look at the same place as this one */
static void compare_follow(CompareWindow *cw, ComparePane *leader)
{
	gdouble x, y;
	gint i;

	if (cw->busy || !cw->linked) return;
	if (!compare_pane_get_position(leader, &x, &y)) return;

	cw->x = x - leader->x;
	cw->y = y - leader->y;

	cw->busy = TRUE;
	for (i = 0; i < cw->count; i++)
		{
		ComparePane *pane = &cw->pane[i];

		if (pane != leader) compare_pane_set_position(pane, cw->x + pane->x, cw->y + pane->y);
		}
	cw->busy = FALSE;
}

static void compare_set_linked(CompareWindow *cw, gint linked)
{
	if (cw->linked == linked) return;
	cw->linked = linked;

	if (linked)
		{
		ComparePane *leader = &cw->pane[cw->active];
		gint i;

		/* keep the difference that was set up while they were apart */
		if (compare_pane_get_position(leader, &cw->x, &cw->y))
			{
			for (i = 0; i < cw->count; i++)
				{
				ComparePane *pane = &cw->pane[i];
				gdouble x, y;

				pane->x = pane->y = 0.0;
				if (compare_pane_get_position(pane, &x, &y))
					{
					pane->x = x - cw->x;
					pane->y = y - cw->y;
					}
				}
			}
		}

	if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(cw->link_button)) != linked)
		{
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(cw->link_button), linked);
		}
}

/* zoom is as for image_zoom_set() */
static void compare_zoom_set(CompareWindow *cw, gdouble zoom)
{
	ComparePane *leader = &cw->pane[cw->active];
	gdouble x, y;
	gint valid;
	gint i;

	valid = compare_pane_get_position(leader, &x, &y);

	cw->busy = TRUE;
	for (i = 0; i < cw->count; i++)
		{
		ComparePane *pane = &cw->pane[i];

		if (cw->linked || pane == leader) image_zoom_set(pane->imd, zoom);
		/* all is visible, so there is nothing to look at anymore */
		if (zoom == 0.0 && cw->linked) pane->x = pane->y = 0.0;
		}
	if (valid && zoom != 0.0) compare_pane_set_position(leader, x, y);
	cw->busy = FALSE;

	compare_follow(cw, leader);
}

/* Multiplies the size of all images, so that images of different size keep
 * showing the same part. x and y are the place to stay at, or negative.
 */
static void compare_zoom_adjust(CompareWindow *cw, gdouble increment, gint x, gint y)
{
	ComparePane *leader = &cw->pane[cw->active];
	gdouble before, factor;
	gint i;

	before = PIXBUF_RENDERER(leader->imd->pr)->scale;
	if (before <= 0.0) return;

	cw->busy = TRUE;
	if (x >= 0 && y >= 0)
		{
		image_zoom_adjust_at_point(leader->imd, increment, x, y);
		}
	else
		{
		image_zoom_adjust(leader->imd, increment);
		}
	factor = PIXBUF_RENDERER(leader->imd->pr)->scale / before;

	for (i = 0; i < cw->count; i++)
		{
		ComparePane *pane = &cw->pane[i];
		gdouble scale;

		if (!cw->linked || pane == leader) continue;

		scale = PIXBUF_RENDERER(pane->imd->pr)->scale * factor;
		if (scale <= 0.0) continue;
		/* below 1.0 zoom is given as a negative divisor */
		image_zoom_set(pane->imd, (scale >= 1.0) ? scale : -1.0 / scale);
		}
	cw->busy = FALSE;

	compare_follow(cw, leader);
}

/*
 *-----------------------------------------------------------------------------
 * images
 *-----------------------------------------------------------------------------
 */

static void compare_pane_label(ComparePane *pane)
{
	CompareWindow *cw = pane->cw;
	const gchar *name;
	gchar *zoom;
	gchar *text;
	gchar *buf;
	gint w = 0, h = 0;

	name = image_get_name(pane->imd);
	if (!name || !image_get_path(pane->imd))
		{
		gtk_label_set_text(GTK_LABEL(pane->label), "");
		return;
		}

	pixbuf_renderer_get_image_size(PIXBUF_RENDERER(pane->imd->pr), &w, &h);
	zoom = image_zoom_get_as_text(pane->imd);

	buf = g_strdup_printf("%s  (%d/%d)  %d x %d  %s", name,
			      pane->index + 1, g_list_length(cw->list), w, h, zoom);
	text = g_markup_printf_escaped((pane->n == cw->active) ? "<b>%s</b>" : "%s", buf);
	gtk_label_set_markup(GTK_LABEL(pane->label), text);

	g_free(text);
	g_free(buf);
	g_free(zoom);
}

static void compare_set_active(CompareWindow *cw, gint n)
{
	gint i;

	if (n < 0 || n >= cw->count) return;

	cw->active = n;
	for (i = 0; i < cw->count; i++) compare_pane_label(&cw->pane[i]);

	gtk_widget_grab_focus(cw->pane[n].imd->widget);
}

static void compare_pane_change(ComparePane *pane, gint index, gdouble zoom)
{
	CompareWindow *cw = pane->cw;
	const gchar *path;
	const gchar *ahead;

	path = g_list_nth_data(cw->list, index);
	pane->index = index;

	cw->busy = TRUE;
	image_change_path(pane->imd, path, zoom);
	cw->busy = FALSE;

	ahead = (path) ? g_list_nth_data(cw->list, index + 1) : NULL;
	if (enable_read_ahead && ahead) image_prebuffer_set(pane->imd, ahead);

	compare_pane_label(pane);
}

static void compare_step(CompareWindow *cw, gint step)
{
	ComparePane *pane = &cw->pane[cw->active];
	gint index;

	index = pane->index + step;
	if (index < 0 || index >= g_list_length(cw->list)) return;

	/* stay at the same place, to look at the same detail in the next image */
	compare_pane_change(pane, index, image_zoom_get(pane->imd));
}

static void compare_step_to_end(CompareWindow *cw, gint last)
{
	ComparePane *pane = &cw->pane[cw->active];
	gint index;

	index = (last) ? g_list_length(cw->list) - 1 : 0;
	if (index < 0 || index == pane->index) return;

	compare_pane_change(pane, index, image_zoom_get(pane->imd));
}

/*
 *-----------------------------------------------------------------------------
 * window
 *-----------------------------------------------------------------------------
 */

static void compare_set_histogram(CompareWindow *cw, gint enable)
{
	gint i;

	cw->histogram = enable;
	for (i = 0; i < cw->count; i++) image_osd_histogram_set(cw->pane[i].imd, enable);
}

static void compare_fullscreen_toggle(CompareWindow *cw)
{
	cw->fullscreen = !cw->fullscreen;

	if (cw->fullscreen)
		{
		gtk_window_fullscreen(GTK_WINDOW(cw->window));
		}
	else
		{
		gtk_window_unfullscreen(GTK_WINDOW(cw->window));
		}
}

static void compare_window_close(CompareWindow *cw)
{
	gtk_widget_destroy(cw->window);
}

static void compare_destroy_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;
	gint i;

	compare_window_list = g_list_remove(compare_window_list, cw);

	/* the images go after this */
	for (i = 0; i < cw->count; i++)
		{
		ImageWindow *imd = cw->pane[i].imd;

		image_set_update_func(imd, NULL, NULL);
		image_set_button_func(imd, NULL, NULL);
		image_set_scroll_func(imd, NULL, NULL);
		image_set_scroll_notify_func(imd, NULL, NULL);
		image_set_complete_func(imd, NULL, NULL);
		}

	path_list_free(cw->list);
	g_free(cw);
}

static gint compare_delete_cb(GtkWidget *widget, GdkEventAny *event, gpointer data)
{
	CompareWindow *cw = data;

	compare_window_close(cw);
	return TRUE;
}

/*
 *-----------------------------------------------------------------------------
 * menu
 *-----------------------------------------------------------------------------
 */

static const gchar *compare_active_path(CompareWindow *cw)
{
	return image_get_path(cw->pane[cw->active].imd);
}

static void compare_menu_zoom_in_cb(GtkWidget *widget, gpointer data)
{
	compare_zoom_adjust(data, get_zoom_increment(), -1, -1);
}

static void compare_menu_zoom_out_cb(GtkWidget *widget, gpointer data)
{
	compare_zoom_adjust(data, -get_zoom_increment(), -1, -1);
}

static void compare_menu_zoom_1_1_cb(GtkWidget *widget, gpointer data)
{
	compare_zoom_set(data, 1.0);
}

static void compare_menu_zoom_fit_cb(GtkWidget *widget, gpointer data)
{
	compare_zoom_set(data, 0.0);
}

static void compare_menu_link_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	compare_set_linked(cw, !cw->linked);
}

static void compare_menu_histogram_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	compare_set_histogram(cw, !cw->histogram);
}

static void compare_menu_fullscreen_cb(GtkWidget *widget, gpointer data)
{
	compare_fullscreen_toggle(data);
}

static void compare_menu_view_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	layout_image_set_path(NULL, compare_active_path(cw));
}

static void compare_menu_info_cb(GtkWidget *widget, gpointer data)
{
	info_window_new(compare_active_path(data), NULL);
}

static void compare_menu_copy_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	file_util_copy(compare_active_path(cw), NULL, NULL, cw->window);
}

static void compare_menu_move_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	file_util_move(compare_active_path(cw), NULL, NULL, cw->window);
}

static void compare_menu_rename_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	file_util_rename(compare_active_path(cw), NULL, cw->window);
}

static void compare_menu_delete_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	file_util_delete(compare_active_path(cw), NULL, cw->window);
}

static void compare_menu_close_cb(GtkWidget *widget, gpointer data)
{
	compare_window_close(data);
}

static GtkWidget *compare_popup_menu(CompareWindow *cw)
{
	GtkWidget *menu;
	gint active;

	active = (compare_active_path(cw) != NULL);

	menu = popup_menu_short_lived();

	menu_item_add_stock(menu, _("Zoom _in"), GTK_STOCK_ZOOM_IN, G_CALLBACK(compare_menu_zoom_in_cb), cw);
	menu_item_last_key(menu, '=', 0);
	menu_item_add_stock(menu, _("Zoom _out"), GTK_STOCK_ZOOM_OUT, G_CALLBACK(compare_menu_zoom_out_cb), cw);
	menu_item_last_key(menu, '-', 0);
	menu_item_add_stock(menu, _("Zoom _1:1"), GTK_STOCK_ZOOM_100, G_CALLBACK(compare_menu_zoom_1_1_cb), cw);
	menu_item_last_key(menu, 'Z', 0);
	menu_item_add_stock(menu, _("Fit image to _window"), GTK_STOCK_ZOOM_FIT, G_CALLBACK(compare_menu_zoom_fit_cb), cw);
	menu_item_last_key(menu, 'X', 0);
	menu_item_add_divider(menu);

	menu_item_add_check(menu, _("Move and zoom _together"), cw->linked, G_CALLBACK(compare_menu_link_cb), cw);
	menu_item_last_key(menu, 'L', 0);
	menu_item_add_check(menu, _("Histo_gram"), cw->histogram, G_CALLBACK(compare_menu_histogram_cb), cw);
	menu_item_last_key(menu, 'G', 0);
	menu_item_add_check(menu, _("_Full screen"), cw->fullscreen, G_CALLBACK(compare_menu_fullscreen_cb), cw);
	menu_item_last_key(menu, 'F', 0);
	menu_item_add_divider(menu);

	menu_item_add_sensitive(menu, _("_View"), active, G_CALLBACK(compare_menu_view_cb), cw);
	menu_item_last_key(menu, GDK_Return, 0);
	menu_item_add_stock_sensitive(menu, _("_Properties"), GTK_STOCK_PROPERTIES, active,
				      G_CALLBACK(compare_menu_info_cb), cw);
	menu_item_last_key(menu, 'P', GDK_CONTROL_MASK);
	menu_item_add_divider(menu);

	menu_item_add_stock_sensitive(menu, _("_Copy..."), GTK_STOCK_COPY, active,
				      G_CALLBACK(compare_menu_copy_cb), cw);
	menu_item_last_key(menu, 'C', GDK_CONTROL_MASK);
	menu_item_add_sensitive(menu, _("_Move..."), active, G_CALLBACK(compare_menu_move_cb), cw);
	menu_item_last_key(menu, 'M', GDK_CONTROL_MASK);
	menu_item_add_sensitive(menu, _("_Rename..."), active, G_CALLBACK(compare_menu_rename_cb), cw);
	menu_item_last_key(menu, 'R', GDK_CONTROL_MASK);
	menu_item_add_stock_sensitive(menu, _("_Delete..."), GTK_STOCK_DELETE, active,
				      G_CALLBACK(compare_menu_delete_cb), cw);
	menu_item_last_key(menu, 'D', GDK_CONTROL_MASK);
	menu_item_add_divider(menu);

	menu_item_add_stock(menu, _("C_lose window"), GTK_STOCK_CLOSE, G_CALLBACK(compare_menu_close_cb), cw);
	menu_item_last_key(menu, 'W', GDK_CONTROL_MASK);

	return menu;
}

/*
 *-----------------------------------------------------------------------------
 * keyboard and mouse
 *-----------------------------------------------------------------------------
 */

static gint compare_key_press_cb(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
	CompareWindow *cw = data;
	ImageWindow *imd = cw->pane[cw->active].imd;
	gint stop_signal = TRUE;
	gint x = 0;
	gint y = 0;

	switch (event->keyval)
		{
		case GDK_Left: case GDK_KP_Left:
			x -= 1;
			break;
		case GDK_Right: case GDK_KP_Right:
			x += 1;
			break;
		case GDK_Up: case GDK_KP_Up:
			y -= 1;
			break;
		case GDK_Down: case GDK_KP_Down:
			y += 1;
			break;
		default:
			break;
		}
	if (x != 0 || y != 0)
		{
		if (event->state & GDK_SHIFT_MASK)
			{
			x *= 3;
			y *= 3;
			}
		keyboard_scroll_calc(&x, &y, event);
		image_scroll(imd, x, y);
		return TRUE;
		}

	if (event->state & GDK_CONTROL_MASK)
		{
		switch (event->keyval)
			{
			case 'C': case 'c':
				compare_menu_copy_cb(NULL, cw);
				break;
			case 'M': case 'm':
				compare_menu_move_cb(NULL, cw);
				break;
			case 'R': case 'r':
				compare_menu_rename_cb(NULL, cw);
				break;
			case 'D': case 'd':
				compare_menu_delete_cb(NULL, cw);
				break;
			case 'P': case 'p':
				compare_menu_info_cb(NULL, cw);
				break;
			case 'W': case 'w':
				compare_window_close(cw);
				break;
			default:
				stop_signal = FALSE;
				break;
			}
		return stop_signal;
		}

	switch (event->keyval)
		{
		case GDK_Tab:
			compare_set_active(cw, (cw->active + 1) % cw->count);
			break;
		case GDK_ISO_Left_Tab:
			compare_set_active(cw, (cw->active + cw->count - 1) % cw->count);
			break;
		case GDK_Page_Up: case GDK_KP_Page_Up:
		case GDK_BackSpace:
		case 'B': case 'b':
			compare_step(cw, -1);
			break;
		case GDK_Page_Down: case GDK_KP_Page_Down:
		case GDK_space:
		case 'N': case 'n':
			compare_step(cw, 1);
			break;
		case GDK_Home: case GDK_KP_Home:
			compare_step_to_end(cw, FALSE);
			break;
		case GDK_End: case GDK_KP_End:
			compare_step_to_end(cw, TRUE);
			break;
		case '+': case '=': case GDK_KP_Add:
			compare_zoom_adjust(cw, get_zoom_increment(), -1, -1);
			break;
		case '-': case GDK_KP_Subtract:
			compare_zoom_adjust(cw, -get_zoom_increment(), -1, -1);
			break;
		case 'X': case 'x': case GDK_KP_Multiply:
			compare_zoom_set(cw, 0.0);
			break;
		case 'Z': case 'z': case GDK_KP_Divide:
		case '1':
			compare_zoom_set(cw, 1.0);
			break;
		case '2':
			compare_zoom_set(cw, 2.0);
			break;
		case '3':
			compare_zoom_set(cw, 3.0);
			break;
		case '4':
			compare_zoom_set(cw, 4.0);
			break;
		case 'L': case 'l':
			compare_set_linked(cw, !cw->linked);
			break;
		case 'G': case 'g':
			compare_set_histogram(cw, !cw->histogram);
			break;
		case 'F': case 'f':
		case GDK_F11:
			compare_fullscreen_toggle(cw);
			break;
		case GDK_Return: case GDK_KP_Enter:
			compare_menu_view_cb(NULL, cw);
			break;
		case GDK_Delete: case GDK_KP_Delete:
			if (enable_delete_key) compare_menu_delete_cb(NULL, cw);
			break;
		case GDK_Escape:
			if (cw->fullscreen)
				{
				compare_fullscreen_toggle(cw);
				}
			else
				{
				compare_window_close(cw);
				}
			break;
		case GDK_Menu:
		case GDK_F10:
			popup_menu_at_widget(compare_popup_menu(cw), imd->pr, TRUE);
			break;
		default:
			stop_signal = FALSE;
			break;
		}

	return stop_signal;
}

static void compare_button_cb(ImageWindow *imd, gint button, guint32 time,
			      gdouble x, gdouble y, guint state, gpointer data)
{
	ComparePane *pane = data;

	compare_set_active(pane->cw, pane->n);

	if (button == 3) popup_menu_at_pointer(compare_popup_menu(pane->cw), imd->pr);
}

static void compare_scroll_cb(ImageWindow *imd, GdkScrollDirection direction, guint32 time,
			      gdouble x, gdouble y, guint state, gpointer data)
{
	ComparePane *pane = data;
	CompareWindow *cw = pane->cw;

	if (cw->active != pane->n) compare_set_active(cw, pane->n);

	/* same as in the main window */
	if (state & GDK_CONTROL_MASK)
		{
		if (direction == GDK_SCROLL_UP) compare_zoom_adjust(cw, get_zoom_increment(), x, y);
		if (direction == GDK_SCROLL_DOWN) compare_zoom_adjust(cw, -get_zoom_increment(), x, y);
		}
	else if ((state & GDK_SHIFT_MASK) != (mousewheel_scrolls))
		{
		switch (direction)
			{
			case GDK_SCROLL_UP:
				image_scroll(imd, 0, -MOUSEWHEEL_SCROLL_SIZE);
				break;
			case GDK_SCROLL_DOWN:
				image_scroll(imd, 0, MOUSEWHEEL_SCROLL_SIZE);
				break;
			case GDK_SCROLL_LEFT:
				image_scroll(imd, -MOUSEWHEEL_SCROLL_SIZE, 0);
				break;
			case GDK_SCROLL_RIGHT:
				image_scroll(imd, MOUSEWHEEL_SCROLL_SIZE, 0);
				break;
			default:
				break;
			}
		}
	else
		{
		if (direction == GDK_SCROLL_UP) compare_step(cw, -1);
		if (direction == GDK_SCROLL_DOWN) compare_step(cw, 1);
		}
}

static void compare_scroll_notify_cb(ImageWindow *imd, gint x, gint y, gint width, gint height, gpointer data)
{
	ComparePane *pane = data;

	/* while loading it moves to the start by itself, this puts it back */
	if (imd->completed) compare_follow(pane->cw, pane);
}

static void compare_complete_cb(ImageWindow *imd, gint preload, gpointer data)
{
	ComparePane *pane = data;
	CompareWindow *cw = pane->cw;

	if (preload) return;

	if (cw->linked)
		{
		cw->busy = TRUE;
		compare_pane_set_position(pane, cw->x + pane->x, cw->y + pane->y);
		cw->busy = FALSE;
		}
	compare_pane_label(pane);
}

static void compare_update_cb(ImageWindow *imd, gpointer data)
{
	compare_pane_label(data);
}

static void compare_link_toggled_cb(GtkWidget *widget, gpointer data)
{
	CompareWindow *cw = data;

	compare_set_linked(cw, gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget)));
	gtk_widget_grab_focus(cw->pane[cw->active].imd->widget);
}

/*
 *-----------------------------------------------------------------------------
 * window setup
 *-----------------------------------------------------------------------------
 */

static void compare_pane_new(CompareWindow *cw, gint n, GtkWidget *grid, gint columns)
{
	ComparePane *pane = &cw->pane[n];
	GtkWidget *vbox;
	gint input, screen, use_image;

	pane->cw = cw;
	pane->n = n;

	vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(vbox, TRUE);
	gtk_widget_set_vexpand(vbox, TRUE);
	gtk_grid_attach(GTK_GRID(grid), vbox, n % columns, n / columns, 1, 1);
	gtk_widget_show(vbox);

	pane->label = gtk_label_new("");
	/* a long name must not make one image wider than the others */
	gtk_label_set_ellipsize(GTK_LABEL(pane->label), PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_width_chars(GTK_LABEL(pane->label), 10);
	gtk_label_set_max_width_chars(GTK_LABEL(pane->label), 10);
	gtk_box_pack_start(GTK_BOX(vbox), pane->label, FALSE, FALSE, PREF_PAD_GAP);
	gtk_widget_show(pane->label);

	pane->imd = image_new(TRUE);
	if (black_window_background) image_background_set_black(pane->imd, TRUE);
	image_auto_refresh(pane->imd, 0);

	if (layout_image_color_profile_get(NULL, &input, &screen, &use_image))
		{
		image_color_profile_set(pane->imd, input, screen, use_image);
		image_color_profile_set_use(pane->imd, layout_image_color_profile_get_use(NULL));
		}

	image_set_update_func(pane->imd, compare_update_cb, pane);
	image_set_button_func(pane->imd, compare_button_cb, pane);
	image_set_scroll_func(pane->imd, compare_scroll_cb, pane);
	image_set_scroll_notify_func(pane->imd, compare_scroll_notify_cb, pane);
	image_set_complete_func(pane->imd, compare_complete_cb, pane);

	gtk_box_pack_start(GTK_BOX(vbox), pane->imd->widget, TRUE, TRUE, 0);
	gtk_widget_show(pane->imd->widget);
}

static gint compare_list_index(GList *list, const gchar *path)
{
	gint i = 0;

	while (list)
		{
		if (strcmp(list->data, path) == 0) return i;
		list = list->next;
		i++;
		}

	return -1;
}

void compare_window_new(GList *list, GList *pool)
{
	CompareWindow *cw;
	GtkWidget *vbox;
	GtkWidget *hbox;
	GtkWidget *grid;
	GList *work;
	gint index[COMPARE_MAX];
	gint count = 0;
	gint i;

	/* with more images than fit, step through these */
	if (!pool || g_list_length(list) > COMPARE_MAX) pool = list;

	for (work = list; work && count < COMPARE_MAX; work = work->next)
		{
		index[count] = compare_list_index(pool, work->data);
		if (index[count] >= 0) count++;
		}
	if (count == 1)
		{
		/* the next one, or the one before the last */
		index[1] = index[0] + 1;
		if (index[1] >= g_list_length(pool)) index[1] = index[0] - 1;
		if (index[1] >= 0) count++;
		}
	if (count < 2) return;

	cw = g_new0(CompareWindow, 1);
	cw->list = path_list_copy(pool);
	cw->count = count;
	cw->linked = TRUE;
	cw->x = cw->y = 0.5;

	cw->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
	gtk_window_set_title(GTK_WINDOW(cw->window), _("Compare images - GQview"));
	gtk_window_set_default_size(GTK_WINDOW(cw->window), COMPARE_WINDOW_DEF_WIDTH, COMPARE_WINDOW_DEF_HEIGHT);
	window_set_icon(cw->window, PIXBUF_INLINE_ICON_VIEW, NULL);

	g_signal_connect(G_OBJECT(cw->window), "delete_event",
			 G_CALLBACK(compare_delete_cb), cw);
	g_signal_connect(G_OBJECT(cw->window), "destroy",
			 G_CALLBACK(compare_destroy_cb), cw);
	g_signal_connect(G_OBJECT(cw->window), "key_press_event",
			 G_CALLBACK(compare_key_press_cb), cw);

	vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_container_add(GTK_CONTAINER(cw->window), vbox);
	gtk_widget_show(vbox);

	grid = gtk_grid_new();
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
	gtk_grid_set_row_homogeneous(GTK_GRID(grid), TRUE);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 2);
	gtk_box_pack_start(GTK_BOX(vbox), grid, TRUE, TRUE, 0);
	gtk_widget_show(grid);

	for (i = 0; i < count; i++) compare_pane_new(cw, i, grid, (count == 4) ? 2 : count);

	hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);
	gtk_widget_show(hbox);

	cw->link_button = gtk_check_button_new_with_label(_("Move and zoom together"));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(cw->link_button), TRUE);
	g_signal_connect(G_OBJECT(cw->link_button), "toggled",
			 G_CALLBACK(compare_link_toggled_cb), cw);
	gtk_box_pack_start(GTK_BOX(hbox), cw->link_button, FALSE, FALSE, PREF_PAD_SPACE);
	gtk_widget_show(cw->link_button);

	compare_window_list = g_list_append(compare_window_list, cw);

	gtk_widget_show(cw->window);

	for (i = 0; i < count; i++) compare_pane_change(&cw->pane[i], index[i], 0.0);
	compare_set_active(cw, 0);
}

/*
 *-----------------------------------------------------------------------------
 * maintenance (for rename, move, remove)
 *-----------------------------------------------------------------------------
 */

void compare_maint_removed(const gchar *path)
{
	GList *work;

	work = compare_window_list;
	while (work)
		{
		CompareWindow *cw = work->data;
		GList *link;
		gint index;
		gint length;
		gint i;

		work = work->next;

		index = compare_list_index(cw->list, path);
		if (index < 0) continue;

		link = g_list_nth(cw->list, index);
		g_free(link->data);
		cw->list = g_list_delete_link(cw->list, link);
		length = g_list_length(cw->list);

		if (length < 1)
			{
			compare_window_close(cw);
			continue;
			}

		for (i = 0; i < cw->count; i++)
			{
			ComparePane *pane = &cw->pane[i];

			if (pane->index == index)
				{
				compare_pane_change(pane, MIN(index, length - 1), image_zoom_get(pane->imd));
				}
			else
				{
				if (pane->index > index) pane->index--;
				compare_pane_label(pane);
				}
			}
		}
}

void compare_maint_renamed(const gchar *source, const gchar *dest)
{
	GList *work;

	for (work = compare_window_list; work; work = work->next)
		{
		CompareWindow *cw = work->data;
		GList *link;
		gint index;
		gint i;

		index = compare_list_index(cw->list, source);
		if (index < 0) continue;

		link = g_list_nth(cw->list, index);
		g_free(link->data);
		link->data = g_strdup(dest);

		for (i = 0; i < cw->count; i++)
			{
			ComparePane *pane = &cw->pane[i];

			if (pane->index != index) continue;

			image_set_path(pane->imd, dest);
			compare_pane_label(pane);
			}
		}
}

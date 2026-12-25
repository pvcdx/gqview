#ifndef GTK3COMPAT_H
#define GTK3COMPAT_H

/* Small helpers easing the GTK2 -> GTK3 port. */

#include <gtk/gtk.h>

/* The GTK_STOCK_* macros reference the deprecated GtkStock typedef, so every use
 * emits a deprecation warning. The stock-id *strings* remain valid (as themed
 * icon-name keys for our gq_stock_* mapping, and as the ids GQview passes around
 * internally), so redefine the ones GQview uses as plain string literals. This
 * must come after <gtk/gtk.h>, which defines them first. */
#undef GTK_STOCK_OK
#undef GTK_STOCK_CANCEL
#undef GTK_STOCK_CLOSE
#undef GTK_STOCK_YES
#undef GTK_STOCK_APPLY
#undef GTK_STOCK_DIALOG_ERROR
#undef GTK_STOCK_DIALOG_WARNING
#undef GTK_STOCK_DIALOG_QUESTION
#undef GTK_STOCK_DIALOG_INFO
#undef GTK_STOCK_DELETE
#undef GTK_STOCK_COPY
#undef GTK_STOCK_CLEAR
#undef GTK_STOCK_FIND
#undef GTK_STOCK_UNDO
#undef GTK_STOCK_CONVERT
#undef GTK_STOCK_NEW
#undef GTK_STOCK_OPEN
#undef GTK_STOCK_SAVE
#undef GTK_STOCK_SAVE_AS
#undef GTK_STOCK_PRINT
#undef GTK_STOCK_PROPERTIES
#undef GTK_STOCK_ADD
#undef GTK_STOCK_REMOVE
#undef GTK_STOCK_GO_FORWARD
#undef GTK_STOCK_GO_BACK
#undef GTK_STOCK_GO_UP
#undef GTK_STOCK_GO_DOWN
#undef GTK_STOCK_GOTO_LAST
#undef GTK_STOCK_HOME
#undef GTK_STOCK_JUMP_TO
#undef GTK_STOCK_ZOOM_IN
#undef GTK_STOCK_ZOOM_OUT
#undef GTK_STOCK_ZOOM_FIT
#undef GTK_STOCK_ZOOM_100
#undef GTK_STOCK_REFRESH
#undef GTK_STOCK_STOP
#undef GTK_STOCK_QUIT
#undef GTK_STOCK_PREFERENCES
#undef GTK_STOCK_MISSING_IMAGE
#undef GTK_STOCK_HELP
#undef GTK_STOCK_INDEX
#undef GTK_STOCK_EXECUTE
#undef GTK_STOCK_SELECT_COLOR
#undef GTK_STOCK_DND_MULTIPLE
#define GTK_STOCK_OK             "gtk-ok"
#define GTK_STOCK_CANCEL         "gtk-cancel"
#define GTK_STOCK_CLOSE          "gtk-close"
#define GTK_STOCK_YES            "gtk-yes"
#define GTK_STOCK_APPLY          "gtk-apply"
#define GTK_STOCK_DIALOG_ERROR   "gtk-dialog-error"
#define GTK_STOCK_DIALOG_WARNING "gtk-dialog-warning"
#define GTK_STOCK_DIALOG_QUESTION "gtk-dialog-question"
#define GTK_STOCK_DIALOG_INFO    "gtk-dialog-info"
#define GTK_STOCK_DELETE         "gtk-delete"
#define GTK_STOCK_COPY           "gtk-copy"
#define GTK_STOCK_CLEAR          "gtk-clear"
#define GTK_STOCK_FIND           "gtk-find"
#define GTK_STOCK_UNDO           "gtk-undo"
#define GTK_STOCK_CONVERT        "gtk-convert"
#define GTK_STOCK_NEW            "gtk-new"
#define GTK_STOCK_OPEN           "gtk-open"
#define GTK_STOCK_SAVE           "gtk-save"
#define GTK_STOCK_SAVE_AS        "gtk-save-as"
#define GTK_STOCK_PRINT          "gtk-print"
#define GTK_STOCK_PROPERTIES     "gtk-properties"
#define GTK_STOCK_ADD            "gtk-add"
#define GTK_STOCK_REMOVE         "gtk-remove"
#define GTK_STOCK_GO_FORWARD     "gtk-go-forward"
#define GTK_STOCK_GO_BACK        "gtk-go-back"
#define GTK_STOCK_GO_UP          "gtk-go-up"
#define GTK_STOCK_GO_DOWN        "gtk-go-down"
#define GTK_STOCK_GOTO_LAST      "gtk-goto-last"
#define GTK_STOCK_HOME           "gtk-home"
#define GTK_STOCK_JUMP_TO        "gtk-jump-to"
#define GTK_STOCK_ZOOM_IN        "gtk-zoom-in"
#define GTK_STOCK_ZOOM_OUT       "gtk-zoom-out"
#define GTK_STOCK_ZOOM_FIT       "gtk-zoom-fit"
#define GTK_STOCK_ZOOM_100       "gtk-zoom-100"
#define GTK_STOCK_REFRESH        "gtk-refresh"
#define GTK_STOCK_STOP           "gtk-stop"
#define GTK_STOCK_QUIT           "gtk-quit"
#define GTK_STOCK_PREFERENCES    "gtk-preferences"
#define GTK_STOCK_MISSING_IMAGE  "gtk-missing-image"
#define GTK_STOCK_HELP           "gtk-help"
#define GTK_STOCK_INDEX          "gtk-index"
#define GTK_STOCK_EXECUTE        "gtk-execute"
#define GTK_STOCK_SELECT_COLOR   "gtk-select-color"
#define GTK_STOCK_DND_MULTIPLE   "gtk-dnd-multiple"

/* GdkRgbDither was removed in GTK3 (Cairo does its own dithering). Keep the
 * type and values so the stored "dither_quality" preference still compiles;
 * the Cairo renderer simply ignores the value.
 */
#ifndef GDK_RGB_DITHER_NONE
typedef enum {
	GDK_RGB_DITHER_NONE,
	GDK_RGB_DITHER_NORMAL,
	GDK_RGB_DITHER_MAX
} GdkRgbDither;
#endif

/* GTK3 made GtkWidget's allocation private; this returns it by value so the
 * old "widget->allocation.field" expressions become "gq_widget_allocation(widget).field".
 */
static inline GtkAllocation gq_widget_allocation(GtkWidget *w)
{
	GtkAllocation a;
	gtk_widget_get_allocation(w, &a);
	return a;
}

/* gdk_screen_width()/height() are deprecated; use the primary monitor's geometry. */
static inline gint gq_screen_width(void)
{
	GdkDisplay *d = gdk_display_get_default();
	GdkMonitor *m = gdk_display_get_primary_monitor(d);
	GdkRectangle geo;
	if (!m) m = gdk_display_get_monitor(d, 0);
	gdk_monitor_get_geometry(m, &geo);
	return geo.width;
}

static inline gint gq_screen_height(void)
{
	GdkDisplay *d = gdk_display_get_default();
	GdkMonitor *m = gdk_display_get_primary_monitor(d);
	GdkRectangle geo;
	if (!m) m = gdk_display_get_monitor(d, 0);
	gdk_monitor_get_geometry(m, &geo);
	return geo.height;
}

/* GtkStyle's base[]/text[]/bg[] colour arrays are deprecated. Fetch themed
 * colours by their standard names instead (theme_base_color, theme_text_color,
 * theme_selected_bg_color, theme_selected_fg_color, theme_bg_color, ...). */
static inline void gq_color_to_rgba(const GdkColor *c, GdkRGBA *rgba)
{
	rgba->red   = c->red   / 65535.0;
	rgba->green = c->green / 65535.0;
	rgba->blue  = c->blue  / 65535.0;
	rgba->alpha = 1.0;
}

static inline void gq_rgba_to_color(const GdkRGBA *rgba, GdkColor *c)
{
	c->pixel = 0;
	c->red   = (guint16)(CLAMP(rgba->red,   0.0, 1.0) * 65535.0 + 0.5);
	c->green = (guint16)(CLAMP(rgba->green, 0.0, 1.0) * 65535.0 + 0.5);
	c->blue  = (guint16)(CLAMP(rgba->blue,  0.0, 1.0) * 65535.0 + 0.5);
}

static inline void gq_widget_theme_color(GtkWidget *widget, const gchar *name, GdkColor *out)
{
	GtkStyleContext *ctx = gtk_widget_get_style_context(widget);
	GdkRGBA rgba = { 0.0, 0.0, 0.0, 1.0 };
	gtk_style_context_lookup_color(ctx, name, &rgba);
	gq_rgba_to_color(&rgba, out);
}

/* In GTK3 all boxes/paneds are plain GtkBox/GtkPaned (GtkVBox/GtkHBox/GtkVPaned are
 * deprecated empty subclasses). gtk_box_new() never produces a GtkVBox, so the old
 * GTK_IS_VBOX/HBOX/VPANED checks are always false now; test the orientation instead. */
#define GQ_IS_VBOX(w)   (GTK_IS_BOX(w) && \
	gtk_orientable_get_orientation(GTK_ORIENTABLE(w)) == GTK_ORIENTATION_VERTICAL)
#define GQ_IS_HBOX(w)   (GTK_IS_BOX(w) && \
	gtk_orientable_get_orientation(GTK_ORIENTABLE(w)) == GTK_ORIENTATION_HORIZONTAL)
#define GQ_IS_VPANED(w) (GTK_IS_PANED(w) && \
	gtk_orientable_get_orientation(GTK_ORIENTABLE(w)) == GTK_ORIENTATION_VERTICAL)

/* GtkStock is deprecated in GTK3; map legacy "gtk-*" stock ids to themed icon
 * names and standard mnemonic labels so the stock-id-based call sites keep working. */
static inline const gchar *gq_stock_to_icon(const gchar *s)
{
	if (!s) return NULL;
	if (!g_strcmp0(s, "gtk-dialog-error"))    return "dialog-error";
	if (!g_strcmp0(s, "gtk-dialog-warning"))  return "dialog-warning";
	if (!g_strcmp0(s, "gtk-dialog-question")) return "dialog-question";
	if (!g_strcmp0(s, "gtk-dialog-info"))     return "dialog-information";
	if (!g_strcmp0(s, "gtk-delete"))      return "edit-delete";
	if (!g_strcmp0(s, "gtk-copy"))        return "edit-copy";
	if (!g_strcmp0(s, "gtk-clear"))       return "edit-clear";
	if (!g_strcmp0(s, "gtk-find"))        return "edit-find";
	if (!g_strcmp0(s, "gtk-undo"))        return "edit-undo";
	if (!g_strcmp0(s, "gtk-new"))         return "document-new";
	if (!g_strcmp0(s, "gtk-open"))        return "document-open";
	if (!g_strcmp0(s, "gtk-save"))        return "document-save";
	if (!g_strcmp0(s, "gtk-save-as"))     return "document-save-as";
	if (!g_strcmp0(s, "gtk-print"))       return "document-print";
	if (!g_strcmp0(s, "gtk-properties"))  return "document-properties";
	if (!g_strcmp0(s, "gtk-add"))         return "list-add";
	if (!g_strcmp0(s, "gtk-remove"))      return "list-remove";
	if (!g_strcmp0(s, "gtk-go-forward"))  return "go-next";
	if (!g_strcmp0(s, "gtk-go-back"))     return "go-previous";
	if (!g_strcmp0(s, "gtk-go-up"))       return "go-up";
	if (!g_strcmp0(s, "gtk-go-down"))     return "go-down";
	if (!g_strcmp0(s, "gtk-goto-last"))   return "go-last";
	if (!g_strcmp0(s, "gtk-home"))        return "go-home";
	if (!g_strcmp0(s, "gtk-jump-to"))     return "go-jump";
	if (!g_strcmp0(s, "gtk-zoom-in"))     return "zoom-in";
	if (!g_strcmp0(s, "gtk-zoom-out"))    return "zoom-out";
	if (!g_strcmp0(s, "gtk-zoom-fit"))    return "zoom-fit-best";
	if (!g_strcmp0(s, "gtk-zoom-100"))    return "zoom-original";
	if (!g_strcmp0(s, "gtk-refresh"))     return "view-refresh";
	if (!g_strcmp0(s, "gtk-stop"))        return "process-stop";
	if (!g_strcmp0(s, "gtk-quit"))        return "application-exit";
	if (!g_strcmp0(s, "gtk-preferences")) return "preferences-system";
	if (!g_strcmp0(s, "gtk-missing-image")) return "image-missing";
	if (!g_strcmp0(s, "gtk-help"))        return "help-browser";
	if (!g_strcmp0(s, "gtk-close"))       return "window-close";
	if (!g_strcmp0(s, "gtk-execute"))     return "system-run";
	if (!g_strcmp0(s, "gtk-index"))       return "view-list-symbolic";
	/* OK/CANCEL/YES/APPLY render as text buttons (no icon) */
	if (!g_strcmp0(s, "gtk-ok") || !g_strcmp0(s, "gtk-cancel") ||
	    !g_strcmp0(s, "gtk-yes") || !g_strcmp0(s, "gtk-apply")) return NULL;
	return s; /* fall back to the legacy name for anything unmapped */
}

static inline const gchar *gq_stock_to_label(const gchar *s)
{
	const gchar *label = NULL;

	if (!s) return NULL;
	if (!g_strcmp0(s, "gtk-ok"))          label = "_OK";
	if (!g_strcmp0(s, "gtk-cancel"))      label = "_Cancel";
	if (!g_strcmp0(s, "gtk-yes"))         label = "_Yes";
	if (!g_strcmp0(s, "gtk-apply"))       label = "_Apply";
	if (!g_strcmp0(s, "gtk-close"))       label = "_Close";
	if (!g_strcmp0(s, "gtk-delete"))      label = "_Delete";
	if (!g_strcmp0(s, "gtk-copy"))        label = "_Copy";
	if (!g_strcmp0(s, "gtk-add"))         label = "_Add";
	if (!g_strcmp0(s, "gtk-remove"))      label = "_Remove";
	if (!g_strcmp0(s, "gtk-new"))         label = "_New";
	if (!g_strcmp0(s, "gtk-open"))        label = "_Open";
	if (!g_strcmp0(s, "gtk-save"))        label = "_Save";
	if (!g_strcmp0(s, "gtk-save-as"))     label = "Save _As";
	if (!g_strcmp0(s, "gtk-print"))       label = "_Print";
	if (!g_strcmp0(s, "gtk-properties"))  label = "_Properties";
	if (!g_strcmp0(s, "gtk-find"))        label = "_Find";
	if (!g_strcmp0(s, "gtk-clear"))       label = "_Clear";
	if (!g_strcmp0(s, "gtk-undo"))        label = "_Undo";
	if (!g_strcmp0(s, "gtk-refresh"))     label = "_Refresh";
	if (!g_strcmp0(s, "gtk-stop"))        label = "_Stop";
	if (!g_strcmp0(s, "gtk-quit"))        label = "_Quit";
	if (!g_strcmp0(s, "gtk-preferences")) label = "_Preferences";
	if (!g_strcmp0(s, "gtk-help"))        label = "_Help";
	if (!g_strcmp0(s, "gtk-home"))        label = "_Home";
	if (!g_strcmp0(s, "gtk-execute"))     label = "_Execute";
	if (!label) return NULL;

	/* GTK still ships translations of its own stock labels, use those */
	return g_dpgettext2("gtk30", "Stock label", label);
}


static inline GtkWidget *gq_image_new_from_stock(const gchar *stock_id, GtkIconSize size)
{
	const gchar *icon = gq_stock_to_icon(stock_id);
	return gtk_image_new_from_icon_name(icon ? icon : stock_id, size);
}

static inline GtkWidget *gq_button_new_from_stock(const gchar *stock_id)
{
	const gchar *label = gq_stock_to_label(stock_id);
	const gchar *icon = gq_stock_to_icon(stock_id);
	GtkWidget *b = gtk_button_new_with_mnemonic(label ? label : stock_id);
	if (icon)
		{
		gtk_button_set_image(GTK_BUTTON(b),
				     gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_BUTTON));
		gtk_button_set_always_show_image(GTK_BUTTON(b), TRUE);
		}
	return b;
}

/* GtkArrow is removed in GTK3; use symbolic pan icons instead. */
static inline const gchar *gq_arrow_icon(GtkArrowType t)
{
	return (t == GTK_ARROW_UP)   ? "pan-up-symbolic" :
	       (t == GTK_ARROW_DOWN) ? "pan-down-symbolic" :
	       (t == GTK_ARROW_LEFT) ? "pan-start-symbolic" :
				       "pan-end-symbolic";
}

static inline GtkWidget *gq_arrow_new(GtkArrowType t)
{
	return gtk_image_new_from_icon_name(gq_arrow_icon(t), GTK_ICON_SIZE_BUTTON);
}

static inline void gq_arrow_set(GtkWidget *w, GtkArrowType t)
{
	gtk_image_set_from_icon_name(GTK_IMAGE(w), gq_arrow_icon(t), GTK_ICON_SIZE_BUTTON);
}

/* Per-screen monitor API is deprecated; monitors now hang off the display. */
static inline gint gq_screen_n_monitors(GdkScreen *screen)
{
	return gdk_display_get_n_monitors(gdk_screen_get_display(screen));
}

static inline void gq_screen_monitor_geometry(GdkScreen *screen, gint n, GdkRectangle *geom)
{
	GdkMonitor *m = gdk_display_get_monitor(gdk_screen_get_display(screen), n);
	if (m) gdk_monitor_get_geometry(m, geom);
}

static inline gint gq_screen_monitor_at_window(GdkScreen *screen, GdkWindow *window)
{
	GdkDisplay *d = gdk_screen_get_display(screen);
	GdkMonitor *m = gdk_display_get_monitor_at_window(d, window);
	gint n = gdk_display_get_n_monitors(d);
	gint i;
	for (i = 0; i < n; i++)
		if (gdk_display_get_monitor(d, i) == m) return i;
	return 0;
}

/* gdk_pointer/keyboard_grab are deprecated in GTK3; route through the default seat. */
static inline void gq_seat_pointer_grab(GdkWindow *window, gboolean owner_events)
{
	GdkSeat *seat = gdk_display_get_default_seat(gdk_window_get_display(window));
	gdk_seat_grab(seat, window, GDK_SEAT_CAPABILITY_ALL_POINTING, owner_events,
		      NULL, NULL, NULL, NULL);
}

static inline void gq_seat_all_grab(GdkWindow *window, gboolean owner_events)
{
	GdkSeat *seat = gdk_display_get_default_seat(gdk_window_get_display(window));
	gdk_seat_grab(seat, window, GDK_SEAT_CAPABILITY_ALL, owner_events,
		      NULL, NULL, NULL, NULL);
}

static inline void gq_seat_ungrab(void)
{
	gdk_seat_ungrab(gdk_display_get_default_seat(gdk_display_get_default()));
}

static inline gboolean gq_pointer_is_grabbed(void)
{
	GdkDisplay *d = gdk_display_get_default();
	GdkDevice *ptr = gdk_seat_get_pointer(gdk_display_get_default_seat(d));
	return (ptr != NULL && gdk_display_device_is_grabbed(d, ptr));
}

/* GtkTable is deprecated in GTK3; these wrappers implement the old API on GtkGrid
 * so the existing (left,right,top,bottom + attach-options + padding) call sites keep
 * their exact layout behaviour. */
static inline GtkWidget *gq_table_new(guint rows, guint cols, gboolean homogeneous)
{
	GtkWidget *grid = gtk_grid_new();
	(void)rows; (void)cols;
	gtk_grid_set_row_homogeneous(GTK_GRID(grid), homogeneous);
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), homogeneous);
	return grid;
}

static inline void gq_table_set_row_spacings(GtkWidget *t, guint s)
{ gtk_grid_set_row_spacing(GTK_GRID(t), s); }

static inline void gq_table_set_col_spacings(GtkWidget *t, guint s)
{ gtk_grid_set_column_spacing(GTK_GRID(t), s); }

static inline void gq_table_attach(GtkWidget *t, GtkWidget *child,
				   guint left, guint right, guint top, guint bottom,
				   GtkAttachOptions xopt, GtkAttachOptions yopt,
				   guint xpad, guint ypad)
{
	gtk_widget_set_hexpand(child, (xopt & GTK_EXPAND) != 0);
	gtk_widget_set_vexpand(child, (yopt & GTK_EXPAND) != 0);
	gtk_widget_set_halign(child, (xopt & GTK_FILL) ? GTK_ALIGN_FILL : GTK_ALIGN_START);
	gtk_widget_set_valign(child, (yopt & GTK_FILL) ? GTK_ALIGN_FILL : GTK_ALIGN_CENTER);
	if (xpad) { gtk_widget_set_margin_start(child, xpad); gtk_widget_set_margin_end(child, xpad); }
	if (ypad) { gtk_widget_set_margin_top(child, ypad); gtk_widget_set_margin_bottom(child, ypad); }
	gtk_grid_attach(GTK_GRID(t), child, left, top, right - left, bottom - top);
}

static inline void gq_table_attach_defaults(GtkWidget *t, GtkWidget *child,
					    guint left, guint right, guint top, guint bottom)
{
	gtk_widget_set_hexpand(child, TRUE);
	gtk_widget_set_vexpand(child, TRUE);
	gtk_widget_set_halign(child, GTK_ALIGN_FILL);
	gtk_widget_set_valign(child, GTK_ALIGN_FILL);
	gtk_grid_attach(GTK_GRID(t), child, left, top, right - left, bottom - top);
}

/* gdk_window_get_pointer() is deprecated; route through the seat's pointer device. */
static inline GdkWindow *gq_window_get_pointer(GdkWindow *window, gint *x, gint *y, GdkModifierType *mask)
{
	GdkDisplay *d = gdk_window_get_display(window);
	GdkDevice *ptr = gdk_seat_get_pointer(gdk_display_get_default_seat(d));
	return gdk_window_get_device_position(window, ptr, x, y, mask);
}

#endif /* GTK3COMPAT_H */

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


#ifndef HDR_H
#define HDR_H

#include <gdk-pixbuf/gdk-pixbuf.h>


typedef struct _HdrInfo HdrInfo;
struct _HdrInfo
{
	guint primaries;	/* code points as in ITU-T H.273 */
	guint transfer;
	gdouble peak;		/* brightest part of the image in cd/m2, 0 when unknown */
};

/* TRUE for the transfer curves that need hdr_pixbuf_to_srgb() */
gint hdr_transfer_is_hdr(guint transfer);

/* Converts the pixels in place to normal brightness and sRGB. */
void hdr_pixbuf_to_srgb(GdkPixbuf *pixbuf, const HdrInfo *info);


#endif

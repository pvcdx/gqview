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


#ifndef COLOR_CICP_H
#define COLOR_CICP_H


/* Makes an ICC profile for a color space given as code points (CICP, ITU-T
 * H.273), as avif and heic files may do instead of including a profile.
 * Returns NULL when the codes are unspecified or not supported, the result
 * must be freed with g_free().
 */
guchar *color_cicp_to_icc(guint primaries, guint transfer, guint *len);


#endif

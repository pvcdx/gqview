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

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include <glib.h>

#include "color-cicp.h"


typedef struct _CicpPrimaries CicpPrimaries;
struct _CicpPrimaries
{
	guint code;
	gdouble r[2], g[2], b[2], white[2];
};

static const CicpPrimaries cicp_primaries[] = {
	/* BT.709, sRGB */
	{ 1,	{ 0.640, 0.330 }, { 0.300, 0.600 }, { 0.150, 0.060 }, { 0.3127, 0.3290 } },
	/* BT.470 M */
	{ 4,	{ 0.670, 0.330 }, { 0.210, 0.710 }, { 0.140, 0.080 }, { 0.3100, 0.3160 } },
	/* BT.470 BG, BT.601 625 lines */
	{ 5,	{ 0.640, 0.330 }, { 0.290, 0.600 }, { 0.150, 0.060 }, { 0.3127, 0.3290 } },
	/* BT.601 525 lines, SMPTE 170M and 240M */
	{ 6,	{ 0.630, 0.340 }, { 0.310, 0.595 }, { 0.155, 0.070 }, { 0.3127, 0.3290 } },
	{ 7,	{ 0.630, 0.340 }, { 0.310, 0.595 }, { 0.155, 0.070 }, { 0.3127, 0.3290 } },
	/* BT.2020 and BT.2100 */
	{ 9,	{ 0.708, 0.292 }, { 0.170, 0.797 }, { 0.131, 0.046 }, { 0.3127, 0.3290 } },
	/* DCI-P3 */
	{ 11,	{ 0.680, 0.320 }, { 0.265, 0.690 }, { 0.150, 0.060 }, { 0.3140, 0.3510 } },
	/* Display P3 */
	{ 12,	{ 0.680, 0.320 }, { 0.265, 0.690 }, { 0.150, 0.060 }, { 0.3127, 0.3290 } },
	/* EBU Tech 3213 */
	{ 22,	{ 0.630, 0.340 }, { 0.295, 0.605 }, { 0.155, 0.077 }, { 0.3127, 0.3290 } }
};

static const CicpPrimaries *color_cicp_find(guint code)
{
	guint i;

	for (i = 0; i < G_N_ELEMENTS(cicp_primaries); i++)
		{
		if (cicp_primaries[i].code == code) return &cicp_primaries[i];
		}

	return NULL;
}

/* determinant of the matrix with columns a, b, c */
static gdouble color_cicp_det(const gdouble *a, const gdouble *b, const gdouble *c)
{
	return a[0] * (b[1] * c[2] - c[1] * b[2]) -
	       b[0] * (a[1] * c[2] - c[1] * a[2]) +
	       c[0] * (a[1] * b[2] - b[1] * a[2]);
}

static void color_cicp_xyz(const gdouble *xy, gdouble *xyz)
{
	xyz[0] = xy[0] / xy[1];
	xyz[1] = 1.0;
	xyz[2] = (1.0 - xy[0] - xy[1]) / xy[1];
}

/* columns of the RGB to XYZ matrix */
static void color_cicp_columns(const CicpPrimaries *p, gdouble col[3][3])
{
	gdouble white[3];
	gdouble det;
	gdouble f[3];
	gint i, n;

	color_cicp_xyz(p->r, col[0]);
	color_cicp_xyz(p->g, col[1]);
	color_cicp_xyz(p->b, col[2]);
	color_cicp_xyz(p->white, white);

	det = color_cicp_det(col[0], col[1], col[2]);
	f[0] = color_cicp_det(white, col[1], col[2]) / det;
	f[1] = color_cicp_det(col[0], white, col[2]) / det;
	f[2] = color_cicp_det(col[0], col[1], white) / det;

	for (n = 0; n < 3; n++)
		for (i = 0; i < 3; i++) col[n][i] *= f[n];
}

gint color_cicp_to_srgb_matrix(guint primaries, gdouble *matrix, gdouble *luminance)
{
	const CicpPrimaries *p;
	gdouble in[3][3];
	gdouble out[3][3];
	gdouble det;
	gint n;

	p = color_cicp_find(primaries);
	if (!p) return FALSE;

	color_cicp_columns(p, in);
	color_cicp_columns(color_cicp_find(1), out);
	det = color_cicp_det(out[0], out[1], out[2]);

	for (n = 0; n < 3; n++)
		{
		matrix[n] = color_cicp_det(in[n], out[1], out[2]) / det;
		matrix[3 + n] = color_cicp_det(out[0], in[n], out[2]) / det;
		matrix[6 + n] = color_cicp_det(out[0], out[1], in[n]) / det;
		luminance[n] = in[n][1];
		}

	return TRUE;
}


#ifdef HAVE_LCMS

#include <lcms2.h>


#define CICP_UNSPECIFIED 2

static cmsToneCurve *color_cicp_curve(guint transfer)
{
	static const cmsFloat64Number srgb[5] = { 2.4, 1.0 / 1.055, 0.055 / 1.055, 1.0 / 12.92, 0.04045 };

	switch (transfer)
		{
		case 1: case 6: case 14: case 15:
			/* Video curves. Still images marked like this are nearly always
			 * made from sRGB pictures, so show them the way browsers do.
			 */
		case 13:
			return cmsBuildParametricToneCurve(NULL, 4, srgb);
		case 4:
			return cmsBuildGamma(NULL, 2.2);
		case 5:
			return cmsBuildGamma(NULL, 2.8);
		case 8:
			return cmsBuildGamma(NULL, 1.0);
		default:
			/* PQ (16) and HLG (18) are not handled here, see hdr.c */
			break;
		}

	return NULL;
}

guchar *color_cicp_to_icc(guint primaries, guint transfer, guint *len)
{
	const CicpPrimaries *p;
	cmsCIExyY white;
	cmsCIExyYTRIPLE rgb;
	cmsToneCurve *curve;
	cmsToneCurve *curves[3];
	cmsHPROFILE profile;
	cmsUInt32Number size = 0;
	guchar *data = NULL;

	if (primaries == CICP_UNSPECIFIED && transfer == CICP_UNSPECIFIED) return NULL;

	/* only one of them given: the other one is most likely that of sRGB */
	if (primaries == CICP_UNSPECIFIED) primaries = 1;
	if (transfer == CICP_UNSPECIFIED) transfer = 13;

	p = color_cicp_find(primaries);
	if (!p) return NULL;

	curve = color_cicp_curve(transfer);
	if (!curve) return NULL;

	white.x = p->white[0];
	white.y = p->white[1];
	white.Y = 1.0;
	rgb.Red.x = p->r[0];
	rgb.Red.y = p->r[1];
	rgb.Red.Y = 1.0;
	rgb.Green.x = p->g[0];
	rgb.Green.y = p->g[1];
	rgb.Green.Y = 1.0;
	rgb.Blue.x = p->b[0];
	rgb.Blue.y = p->b[1];
	rgb.Blue.Y = 1.0;
	curves[0] = curves[1] = curves[2] = curve;

	profile = cmsCreateRGBProfile(&white, &rgb, curves);
	cmsFreeToneCurve(curve);
	if (!profile) return NULL;

	if (cmsSaveProfileToMem(profile, NULL, &size) && size > 0)
		{
		data = g_malloc(size);
		if (cmsSaveProfileToMem(profile, data, &size))
			{
			*len = size;
			}
		else
			{
			g_free(data);
			data = NULL;
			}
		}
	cmsCloseProfile(profile);

	return data;
}

#else

guchar *color_cicp_to_icc(guint primaries, guint transfer, guint *len)
{
	/* no op */
	return NULL;
}

#endif

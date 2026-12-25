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

#include <math.h>

#include <glib.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include "hdr.h"
#include "color-cicp.h"


#define HDR_TRANSFER_PQ 16
#define HDR_TRANSFER_HLG 18

/* The brightness of white paper in an HDR picture (ITU-R BT.2408), this is
 * what becomes full white on a normal screen.
 */
#define HDR_WHITE 203.0

/* assumed when the file does not tell, most HDR pictures are made for this */
#define HDR_PEAK_DEFAULT 1000.0
#define HDR_PEAK_MAX 10000.0

/* number of steps in the output and brightness tables */
#define HDR_STEPS 4096


gint hdr_transfer_is_hdr(guint transfer)
{
	return (transfer == HDR_TRANSFER_PQ || transfer == HDR_TRANSFER_HLG);
}

/* SMPTE ST 2084 (PQ), brightness is in cd/m2 */
static gdouble hdr_pq_to_linear(gdouble v)
{
	gdouble p;

	p = pow(v, 1.0 / 78.84375);
	return HDR_PEAK_MAX * pow(MAX(p - 0.8359375, 0.0) / (18.8515625 - 18.6875 * p), 1.0 / 0.1593017578125);
}

static gdouble hdr_linear_to_pq(gdouble l)
{
	gdouble p;

	p = pow(MAX(l, 0.0) / HDR_PEAK_MAX, 0.1593017578125);
	return pow((0.8359375 + 18.8515625 * p) / (1.0 + 18.6875 * p), 78.84375);
}

/* ITU-R BT.2100 (HLG), gives scene light from 0.0 to 1.0 */
static gdouble hdr_hlg_to_linear(gdouble v)
{
	if (v <= 0.5) return v * v / 3.0;
	return (exp((v - 0.55991073) / 0.17883277) + 0.28466892) / 12.0;
}

static gdouble hdr_srgb_encode(gdouble v)
{
	if (v <= 0.0031308) return v * 12.92;
	return 1.055 * pow(v, 1.0 / 2.4) - 0.055;
}

/* The tone curve of ITU-R BT.2390: leaves the darker part alone and rolls off
 * the highlights, so that peak becomes white. Input in cd/m2, output is 0.0 to 1.0
 */
static gdouble hdr_tone_curve(gdouble l, gdouble peak)
{
	gdouble pq_peak;
	gdouble max, knee;
	gdouble e;

	if (peak <= HDR_WHITE) return MIN(l / HDR_WHITE, 1.0);

	pq_peak = hdr_linear_to_pq(peak);
	max = hdr_linear_to_pq(HDR_WHITE) / pq_peak;
	knee = MAX(1.5 * max - 0.5, 0.0);

	e = MIN(hdr_linear_to_pq(l) / pq_peak, 1.0);
	if (e > knee)
		{
		gdouble t, t2, t3;

		t = (e - knee) / (1.0 - knee);
		t2 = t * t;
		t3 = t2 * t;
		e = (2.0 * t3 - 3.0 * t2 + 1.0) * knee +
		    (t3 - 2.0 * t2 + t) * (1.0 - knee) +
		    (-2.0 * t3 + 3.0 * t2) * max;
		}

	return CLAMP(hdr_pq_to_linear(e * pq_peak) / HDR_WHITE, 0.0, 1.0);
}

void hdr_pixbuf_to_srgb(GdkPixbuf *pixbuf, const HdrInfo *info)
{
	gfloat linear[256];		/* pixel value to light */
	gfloat gain[HDR_STEPS + 1];	/* tone curve as a factor, by square root of light */
	gfloat system_gain[HDR_STEPS + 1];
	guchar encode[HDR_STEPS + 1];	/* square root of light to sRGB pixel value */
	gdouble matrix[9];
	gdouble luminance[3];
	gfloat m[9];
	gfloat lr, lg, lb;
	gdouble peak;
	gint hlg;
	guchar *pixels;
	gint width, height, rowstride, channels;
	gint x, y, i;

	if (!pixbuf || !info || !hdr_transfer_is_hdr(info->transfer)) return;
	if (gdk_pixbuf_get_bits_per_sample(pixbuf) != 8) return;

	if (!color_cicp_to_srgb_matrix(info->primaries, matrix, luminance) &&
	    !color_cicp_to_srgb_matrix(9, matrix, luminance)) return;

	hlg = (info->transfer == HDR_TRANSFER_HLG);

	/* HLG is relative, it is made to be shown at the default peak */
	peak = (hlg || info->peak <= 0.0) ? HDR_PEAK_DEFAULT : CLAMP(info->peak, HDR_WHITE, HDR_PEAK_MAX);

	/* light is relative to peak from here on */
	for (i = 0; i < 256; i++)
		{
		gdouble v = i / 255.0;

		linear[i] = (hlg) ? hdr_hlg_to_linear(v) : MIN(hdr_pq_to_linear(v) / peak, 1.0);
		}
	for (i = 0; i <= HDR_STEPS; i++)
		{
		gdouble l = (gdouble)i / HDR_STEPS;

		l = l * l;
		/* in darkness the tone curve is a straight line */
		if (l < 1e-6) l = 1e-6;
		gain[i] = hdr_tone_curve(l * peak, peak) / l;
		system_gain[i] = pow(l, 0.2);
		encode[i] = (guchar)(hdr_srgb_encode(((gdouble)i / HDR_STEPS) * ((gdouble)i / HDR_STEPS)) * 255.0 + 0.5);
		}
	for (i = 0; i < 9; i++) m[i] = matrix[i];
	lr = luminance[0];
	lg = luminance[1];
	lb = luminance[2];

	pixels = gdk_pixbuf_get_pixels(pixbuf);
	width = gdk_pixbuf_get_width(pixbuf);
	height = gdk_pixbuf_get_height(pixbuf);
	rowstride = gdk_pixbuf_get_rowstride(pixbuf);
	channels = gdk_pixbuf_get_n_channels(pixbuf);

	for (y = 0; y < height; y++)
		{
		guchar *p = pixels + (gsize)y * rowstride;

		for (x = 0; x < width; x++)
			{
			gfloat r, g, b, max, f;
			gfloat out[3];

			r = linear[p[0]];
			g = linear[p[1]];
			b = linear[p[2]];

			if (hlg)
				{
				/* the system gamma of BT.2100, 1.2 at the default peak */
				f = lr * r + lg * g + lb * b;
				f = system_gain[(gint)(sqrtf(CLAMP(f, 0.0f, 1.0f)) * HDR_STEPS + 0.5f)];
				r *= f;
				g *= f;
				b *= f;
				}

			/* the same factor for all three keeps the hue */
			max = MAX(r, MAX(g, b));
			f = gain[(gint)(sqrtf(MIN(max, 1.0f)) * HDR_STEPS + 0.5f)];
			r *= f;
			g *= f;
			b *= f;

			out[0] = m[0] * r + m[1] * g + m[2] * b;
			out[1] = m[3] * r + m[4] * g + m[5] * b;
			out[2] = m[6] * r + m[7] * g + m[8] * b;

			for (i = 0; i < 3; i++)
				{
				p[i] = encode[(gint)(sqrtf(CLAMP(out[i], 0.0f, 1.0f)) * HDR_STEPS + 0.5f)];
				}

			p += channels;
			}
		}
}

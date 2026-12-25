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

#include <stdio.h>
#include <string.h>

#include <glib.h>

#include "intl.h"

#include "format_preview.h"

#include "exif.h"


/* Limits against damaged files with tables that point to each other or claim
 * a huge number of entries, real files stay far below.
 */
#define PREVIEW_MAX_TABLES 64
#define PREVIEW_MAX_SUBTABLES 16
#define PREVIEW_MAX_SEGMENTS 256
#define PREVIEW_MAX_TRACKS 16

typedef struct _PreviewScan PreviewScan;
struct _PreviewScan
{
	unsigned char *data;
	guint len;
	ExifByteOrder bo;
	guint tables;

	guint offset;	/* best image so far */
	guint64 area;
};


/* Gets the size of a jpeg. Raw data can be stored as lossless jpeg, which
 * can not be shown, so that one does not count.
 */
static gint preview_jpeg_size(PreviewScan *ps, guint offset, guint *width, guint *height)
{
	unsigned char *p = ps->data;
	guint n;

	if (!exif_range_ok(ps->len, offset, 4) ||
	    p[offset] != 0xff || p[offset + 1] != 0xd8) return FALSE;
	offset += 2;

	for (n = 0; n < PREVIEW_MAX_SEGMENTS; n++)
		{
		guint marker;
		guint length;

		if (!exif_range_ok(ps->len, offset, 9) || p[offset] != 0xff) return FALSE;

		marker = p[offset + 1];
		if (marker == 0xff)
			{
			/* fill byte */
			offset++;
			continue;
			}

		if (marker >= 0xc0 && marker <= 0xc2)
			{
			*height = exif_byte_get_int16(p + offset + 5, EXIF_BYTE_ORDER_MOTOROLA);
			*width = exif_byte_get_int16(p + offset + 7, EXIF_BYTE_ORDER_MOTOROLA);
			return (*width > 0 && *height > 0);
			}
		/* other kinds of image data, 0xc4 and 0xcc are tables */
		if (marker >= 0xc3 && marker <= 0xcf && marker != 0xc4 && marker != 0xcc) return FALSE;
		if (marker == 0xda || marker == 0xd9) return FALSE;

		length = exif_byte_get_int16(p + offset + 2, EXIF_BYTE_ORDER_MOTOROLA);
		if (length < 2) return FALSE;
		offset += 2 + length;
		}

	return FALSE;
}

static void preview_add(PreviewScan *ps, guint offset)
{
	guint width, height;

	if (offset == 0 || !preview_jpeg_size(ps, offset, &width, &height)) return;

	if ((guint64)width * height > ps->area)
		{
		ps->area = (guint64)width * height;
		ps->offset = offset;
		}
}

/* goes through a tiff table, its sub tables and the ones that follow it */
static void preview_scan_tiff(PreviewScan *ps, guint offset)
{
	while (offset != 0 && ps->tables < PREVIEW_MAX_TABLES)
		{
		unsigned char *p = ps->data;
		guint count;
		guint i;

		ps->tables++;

		if (!exif_range_ok(ps->len, offset, 2)) return;
		count = exif_byte_get_int16(p + offset, ps->bo);
		offset += 2;
		if (!exif_range_ok(ps->len, offset, count * 12)) return;

		for (i = 0; i < count; i++)
			{
			unsigned char *entry = p + offset + i * 12;
			guint tag;
			guint type;
			guint n;
			guint value;

			tag = exif_byte_get_int16(entry, ps->bo);
			type = exif_byte_get_int16(entry + 2, ps->bo);
			n = exif_byte_get_int32(entry + 4, ps->bo);
			value = exif_byte_get_int32(entry + 8, ps->bo);

			switch (tag)
				{
				case 0x002e:	/* Panasonic: the jpeg itself */
					if (n > 4) preview_add(ps, value);
					break;
				case 0x0111:	/* image data in one strip */
				case 0x0201:	/* jpeg thumbnail or preview */
					if (n == 1 && type == EXIF_FORMAT_LONG_UNSIGNED) preview_add(ps, value);
					break;
				case 0x014a:	/* sub tables */
					if (type != EXIF_FORMAT_LONG_UNSIGNED && type != 13) break;
					if (n == 1)
						{
						preview_scan_tiff(ps, value);
						}
					else if (n <= PREVIEW_MAX_SUBTABLES &&
						 exif_range_ok(ps->len, value, n * 4))
						{
						guint k;

						for (k = 0; k < n; k++)
							{
							preview_scan_tiff(ps, exif_byte_get_int32(p + value + k * 4, ps->bo));
							}
						}
					break;
				default:
					break;
				}
			}

		offset += count * 12;
		if (!exif_range_ok(ps->len, offset, 4)) return;
		offset = exif_byte_get_int32(p + offset, ps->bo);
		}
}

static gint preview_result(PreviewScan *ps, guint *image_offset)
{
	if (ps->area == 0) return FALSE;

	if (image_offset) *image_offset = ps->offset;
	return TRUE;
}

gint format_preview_tiff(unsigned char *data, const guint len,
			 guint *image_offset, guint *exif_offset)
{
	PreviewScan ps = { data, len, EXIF_BYTE_ORDER_INTEL, 0, 0, 0 };
	guint offset;

	if (!exif_tiff_directory_offset(data, len, &offset, &ps.bo)) return FALSE;

	preview_scan_tiff(&ps, offset);

	/* the exif data is in the tiff tables */
	if (exif_offset) *exif_offset = 0;
	return preview_result(&ps, image_offset);
}

gint format_preview_rw2(unsigned char *data, const guint len,
			guint *image_offset, guint *exif_offset)
{
	PreviewScan ps = { data, len, EXIF_BYTE_ORDER_INTEL, 0, 0, 0 };

	if (len < 8 || memcmp(data, "IIU\x00", 4) != 0) return FALSE;

	preview_scan_tiff(&ps, exif_byte_get_int32(data + 4, ps.bo));
	if (!preview_result(&ps, image_offset)) return FALSE;

	/* the exif data is in the jpeg */
	if (exif_offset) *exif_offset = ps.offset;
	return TRUE;
}

/*
 *-------------------------------------------------------------------
 * Canon cr3
 *-------------------------------------------------------------------
 */

/* cr3 layout, see exif.c for how boxes work:
     moov
       uuid             (first id below) has the exif data
         CMT1           tiff with the main tags
         CMT2           tiff with the exif tags
       trak             one for each image, the first is a full size jpeg
         mdia minf stbl
           stco or co64 where it is
     uuid               (second id below) has a preview
       PRVW             jpeg of medium size
 */
static const unsigned char cr3_id_exif[16] = {
	0x85, 0xc0, 0xb6, 0x87, 0x82, 0x0f, 0x11, 0xe0, 0x81, 0x11, 0xf4, 0xce, 0x46, 0x2b, 0x6a, 0x48
};
static const unsigned char cr3_id_preview[16] = {
	0xea, 0xf4, 0x2b, 0x5e, 0x1c, 0x98, 0x4b, 0x88, 0xb9, 0xfb, 0xb7, 0xdc, 0x40, 0x6e, 0x4d, 0x16
};

static gint preview_cr3_uuid(ExifBox *parent, const unsigned char *id, ExifBox *box)
{
	guint offset = 0;

	while (exif_box_next(parent->data, parent->size, &offset, box))
		{
		if (memcmp(box->type, "uuid", 4) == 0 &&
		    box->size >= 16 && memcmp(box->data, id, 16) == 0)
			{
			box->data += 16;
			box->size -= 16;
			return TRUE;
			}
		}

	return FALSE;
}

static void preview_cr3_track(PreviewScan *ps, ExifBox *trak)
{
	static const gchar *path[] = { "mdia", "minf", "stbl", NULL };
	ExifBox box = *trak;
	ExifBox co;
	gint i;

	for (i = 0; path[i]; i++)
		{
		if (!exif_box_find(box.data, box.size, path[i], &box)) return;
		}

	/* version and flags, number of offsets, offsets */
	if (exif_box_find(box.data, box.size, "co64", &co))
		{
		if (co.size >= 16 &&
		    exif_byte_get_int32(co.data + 8, EXIF_BYTE_ORDER_MOTOROLA) == 0)
			{
			preview_add(ps, exif_byte_get_int32(co.data + 12, EXIF_BYTE_ORDER_MOTOROLA));
			}
		}
	else if (exif_box_find(box.data, box.size, "stco", &co) && co.size >= 12)
		{
		preview_add(ps, exif_byte_get_int32(co.data + 8, EXIF_BYTE_ORDER_MOTOROLA));
		}
}

gint format_preview_cr3(unsigned char *data, const guint len,
			guint *image_offset, guint *exif_offset)
{
	PreviewScan ps = { data, len, EXIF_BYTE_ORDER_MOTOROLA, 0, 0, 0 };
	ExifBox file = { NULL, data, len };
	ExifBox moov;
	ExifBox box;

	if (exif_box_find(data, len, "moov", &moov))
		{
		guint offset = 0;
		guint n = 0;

		while (n < PREVIEW_MAX_TRACKS && exif_box_next(moov.data, moov.size, &offset, &box))
			{
			if (memcmp(box.type, "trak", 4) != 0) continue;
			preview_cr3_track(&ps, &box);
			n++;
			}
		}

	if (preview_cr3_uuid(&file, cr3_id_preview, &box) && box.size > 8)
		{
		ExifBox prvw;

		/* 8 bytes of unknown use, and 16 bytes in front of the jpeg */
		if (exif_box_find(box.data + 8, box.size - 8, "PRVW", &prvw) && prvw.size > 16)
			{
			preview_add(&ps, (prvw.data - data) + 16);
			}
		}

	if (exif_offset) *exif_offset = 0;
	return preview_result(&ps, image_offset);
}

gint format_preview_cr3_exif(unsigned char *data, const guint len, ExifData *exif)
{
	static const gchar *names[] = { "CMT1", "CMT2", NULL };
	ExifBox moov;
	ExifBox uuid;
	ExifBox box;
	gint i;
	gint res = -1;

	if (!exif_box_find(data, len, "moov", &moov) ||
	    !preview_cr3_uuid(&moov, cr3_id_exif, &uuid)) return -1;

	for (i = 0; names[i]; i++)
		{
		if (exif_box_find(uuid.data, uuid.size, names[i], &box) &&
		    exif_tiff_parse(exif, box.data, box.size, ExifKnownMarkersList) == 0) res = 0;
		}

	return res;
}

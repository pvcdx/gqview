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


#ifndef FORMAT_PREVIEW_H
#define FORMAT_PREVIEW_H


#include "exif.h"


/* These find the largest jpeg image that a raw file contains. */

/* any raw format that is a tiff file */
gint format_preview_tiff(unsigned char *data, const guint len,
			 guint *image_offset, guint *exif_offset);

/* Panasonic and Leica: like tiff, with another number at the start */
gint format_preview_rw2(unsigned char *data, const guint len,
			guint *image_offset, guint *exif_offset);

/* newer Canon cameras, an ISO base media file like avif and heic */
gint format_preview_cr3(unsigned char *data, const guint len,
			guint *image_offset, guint *exif_offset);
gint format_preview_cr3_exif(unsigned char *data, const guint len, ExifData *exif);


#define FORMAT_RAW_TIFF_ENTRY(ext, name) { ext, \
				FORMAT_RAW_MATCH_EXTENSION, 0, "", 0, \
				FORMAT_RAW_EXIF_TIFF, NULL, \
				name, format_preview_tiff }

#define FORMAT_RAW_RW2_ENTRY(ext) { ext, \
				FORMAT_RAW_MATCH_MAGIC,     0, "IIU\x00", 4, \
				FORMAT_RAW_EXIF_JPEG, NULL, \
				"Panasonic raw", format_preview_rw2 }

#define FORMAT_RAW_PREVIEW	FORMAT_RAW_TIFF_ENTRY("dng", "Digital negative"), \
				FORMAT_RAW_TIFF_ENTRY("arw", "Sony raw"), \
				FORMAT_RAW_TIFF_ENTRY("sr2", "Sony raw"), \
				FORMAT_RAW_TIFF_ENTRY("nrw", "Nikon Coolpix raw"), \
				FORMAT_RAW_TIFF_ENTRY("srw", "Samsung raw"), \
				FORMAT_RAW_TIFF_ENTRY("3fr", "Hasselblad raw"), \
				FORMAT_RAW_TIFF_ENTRY("erf", "Epson raw"), \
				FORMAT_RAW_RW2_ENTRY("rw2"), \
				FORMAT_RAW_RW2_ENTRY("rwl"), \
				{ "cr3", \
				  FORMAT_RAW_MATCH_MAGIC,     4, "ftypcrx ", 8, \
				  FORMAT_RAW_EXIF_PROPRIETARY, format_preview_cr3_exif, \
				  "Canon cr3", format_preview_cr3 }


#endif

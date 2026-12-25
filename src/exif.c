/*
 *  GQView
 *  (C) 2006 John Ellis
 *
 *  Authors:
 *    Support for Exif file format, originally written by Eric Swalens.    
 *    Modified by Quy Tonthat
 *
 *    Reimplemented with generic data storage by John Ellis (Nov 2003)
 *
 *  The tags were added with information from the FREE document:
 *     http://www.ba.wakwak.com/~tsuruzoh/Computer/Digicams/exif-e.html
 *
 *  For the official Exif Format, please refer to:
 *     http://www.exif.org
 *     http://www.exif.org/specifications.html (PDF spec sheets)
 *
 *  Notes:
 *     Additional tag formats should be added to the proper
 *     location in ExifKnownMarkersList[].
 *
 *     Human readable ouput (that needs additional processing of data to
 *     be useable) can be defined by adding a key to ExifFormattedList[],
 *     then handling that tag in the function exif_get_formatted_by_key().
 *     The human readable formatted keys must begin with the character 'f'.
 *
 *  Unsupported at this time:
 *     IFD1 (thumbnail)
 *     MakerNote
 *     GPSInfo
 *
 *  TODO:
 *     Convert data to useable form in the ??_as_text function for:
 *        ComponentsConfiguration
 *        UserComment (convert this to UTF-8?)
 *

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

#ifdef HAVE_CONFIG_H
#  include "config.h"
#endif

#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <math.h>
 
#include <glib.h>
#include <gio/gio.h>

#include "intl.h"

#include "exif.h"
#include "color-cicp.h"
#include "hdr.h"

#include "format_raw.h"
#include "ui_fileops.h"


/*
 *-----------------------------------------------------------------------------
 * Tag formats
 *-----------------------------------------------------------------------------
 */

ExifFormatAttrib ExifFormatList[] = {
	{ EXIF_FORMAT_UNKNOWN,		1, "unknown",	"unknown" },
	{ EXIF_FORMAT_BYTE_UNSIGNED,	1, "ubyte",	"unsigned byte" },
	{ EXIF_FORMAT_STRING,		1, "string",	"string" },
	{ EXIF_FORMAT_SHORT_UNSIGNED,	2, "ushort",	"unsigned short" },
	{ EXIF_FORMAT_LONG_UNSIGNED,	4, "ulong",	"unsigned long" },
	{ EXIF_FORMAT_RATIONAL_UNSIGNED,8, "urational",	"unsigned rational" },
	{ EXIF_FORMAT_BYTE,		1, "byte",	"byte" },
	{ EXIF_FORMAT_UNDEFINED,	1, "undefined",	"undefined" },
	{ EXIF_FORMAT_SHORT,		2, "sshort",	"signed short" },
	{ EXIF_FORMAT_LONG,		4, "slong",	"signed long" },
	{ EXIF_FORMAT_RATIONAL,		8, "srational",	"signed rational" },
	{ EXIF_FORMAT_FLOAT,		4, "float",	"float" },
	{ EXIF_FORMAT_DOUBLE,		8, "double",	"double" },
	{ -1, 0, NULL }
};

/* tags that are special, or need special treatment */
#define TAG_EXIFOFFSET          0x8769
#define TAG_EXIFMAKERNOTE	0x927c


/*
 *-----------------------------------------------------------------------------
 * Data
 *-----------------------------------------------------------------------------
 */

static ExifTextList ExifOrientationList[] = {
	{ EXIF_ORIENTATION_UNKNOWN,	N_("unknown") },
	{ EXIF_ORIENTATION_TOP_LEFT,	N_("top left") },
	{ EXIF_ORIENTATION_TOP_RIGHT,	N_("top right") },
	{ EXIF_ORIENTATION_BOTTOM_RIGHT,N_("bottom right") },
	{ EXIF_ORIENTATION_BOTTOM_LEFT,	N_("bottom left") },
	{ EXIF_ORIENTATION_LEFT_TOP,	N_("left top") },
	{ EXIF_ORIENTATION_RIGHT_TOP,	N_("right top") },
	{ EXIF_ORIENTATION_RIGHT_BOTTOM,N_("right bottom") },
	{ EXIF_ORIENTATION_LEFT_BOTTOM,	N_("left bottom") },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifUnitList[] = {
	{ EXIF_UNIT_UNKNOWN,	N_("unknown") },
	{ EXIF_UNIT_NOUNIT,	"" },
	{ EXIF_UNIT_INCH,	N_("inch") },
	{ EXIF_UNIT_CENTIMETER,	N_("centimeter") },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifYCbCrPosList[] = {
	{ 1,	"center" },
	{ 2,	"datum" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifMeteringModeList[] = {
	{ 0,	N_("unknown") },
	{ 1,	N_("average") },
	{ 2,	N_("center weighted") },
	{ 3,	N_("spot") },
	{ 4,	N_("multi-spot") },
	{ 5,	N_("multi-segment") },
	{ 6,	N_("partial") },
	{ 255,	N_("other") },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifExposureProgramList[] = {
	{ 0,	N_("not defined") },
	{ 1,	N_("manual") },
	{ 2,	N_("normal") },
	{ 3,	N_("aperture") },
	{ 4,	N_("shutter") },
	{ 5,	N_("creative") },
	{ 6,	N_("action") },
	{ 7,	N_("portrait") },
	{ 8,	N_("landscape") },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifLightSourceList[] = {
	{ 0,	N_("unknown") },
	{ 1,	N_("daylight") },
	{ 2,	N_("fluorescent") },
	{ 3,	N_("tungsten (incandescent)") },
	{ 4,	N_("flash") },
	{ 9,	"fine weather" },
	{ 10,	"cloudy weather" },
	{ 11,	"shade" },
	{ 12,	"daylight fluorescent" },
	{ 13,	"day white fluorescent" },
	{ 14,	"cool white fluorescent" },
	{ 15,	"while fluorescent" },
	{ 17,	"standard light A" },
	{ 18,	"standard light B" },
	{ 19,	"standard light C" },
	{ 20,	"D55" },
	{ 21,	"D65" },
	{ 22,	"D75" },
	{ 23,	"D50" },
	{ 24,	"ISO studio tungsten" },
	{ 255,	N_("other") },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifFlashList[] = {
	{ 0,	N_("no") },
	{ 1,	N_("yes") },
	{ 5,	N_("yes, not detected by strobe") },
	{ 7,	N_("yes, detected by strobe") },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifColorSpaceList[] = {
	{ 1,	"sRGB" },
	{ 65535,"uncalibrated" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifSensorList[] = {
	{ 1,	"not defined" },
	{ 2,	"1 chip color area" },
	{ 2,	"2 chip color area" },
	{ 4,	"3 chip color area" },
	{ 5,	"color sequential area" },
	{ 7,	"trilinear" },
	{ 8,	"color sequential linear" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifSourceList[] = {
	{ 3,	"digital still camera" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifSceneList[] = {
	{ 1,	"direct photo" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifCustRenderList[] = {
	{ 0,	"normal" },
	{ 1,	"custom" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifExposureModeList[] = {
	{ 0,	"auto" },
	{ 1,	"manual" },
	{ 2,	"auto bracket" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifWhiteBalanceList[] = {
	{ 0,	"auto" },
	{ 1,	"manual" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifSceneCaptureList[] = {
	{ 0,	"standard" },
	{ 1,	"landscape" },
	{ 2,	"portrait" },
	{ 3,	"night scene" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifGainControlList[] = {
	{ 0,	"none" },
	{ 1,	"low gain up" },
	{ 2,	"high gain up" },
	{ 3,	"low gain down" },
	{ 4,	"high gain down" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifContrastList[] = {
	{ 0,	"normal" },
	{ 1,	"soft" },
	{ 2,	"hard" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifSaturationList[] = {
	{ 0,	"normal" },
	{ 1,	"low" },
	{ 2,	"high" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifSharpnessList[] = {
	{ 0,	"normal" },
	{ 1,	"soft" },
	{ 2,	"hard" },
	EXIF_TEXT_LIST_END
};

static ExifTextList ExifSubjectRangeList[] = {
	{ 0,	"unknown" },
	{ 1,	"macro" },
	{ 2,	"close" },
	{ 3,	"distant" },
	EXIF_TEXT_LIST_END
};

ExifMarker ExifKnownMarkersList[] = {
{ 0x010e, EXIF_FORMAT_STRING, -1,		"ImageDescription",	N_("Image description"), NULL },
{ 0x010f, EXIF_FORMAT_STRING, -1,		"Make",			"Camera make", NULL },
{ 0x0110, EXIF_FORMAT_STRING, -1,		"Model",		"Camera model", NULL },
{ 0x0112, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"Orientation",		N_("Orientation"), ExifOrientationList },
{ 0x011a, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"XResolution",		"X resolution", NULL },
{ 0x011b, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"YResolution",		"Y Resolution", NULL },
{ 0x0128, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"ResolutionUnit",	"Resolution units", ExifUnitList },
{ 0x0131, EXIF_FORMAT_STRING, -1, 		"Software",		"Firmware", NULL },
{ 0x0132, EXIF_FORMAT_STRING, 20,		"DateTime",		N_("Date"), NULL },
{ 0x013e, EXIF_FORMAT_RATIONAL_UNSIGNED, 2,	"WhitePoint",		"White point", NULL },
{ 0x013f, EXIF_FORMAT_RATIONAL_UNSIGNED, 6,	"PrimaryChromaticities","Primary chromaticities", NULL },
{ 0x0211, EXIF_FORMAT_RATIONAL_UNSIGNED, 3,	"YCbCrCoefficients",	"YCbCy coefficients", NULL },
{ 0x0213, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"YCbCrPositioning",	"YCbCr positioning", ExifYCbCrPosList },
{ 0x0214, EXIF_FORMAT_RATIONAL_UNSIGNED, 6, 	"ReferenceBlackWhite",	"Black white reference", NULL },
{ 0x8298, EXIF_FORMAT_STRING, -1,		"Copyright",		N_("Copyright"), NULL },
{ 0x8769, EXIF_FORMAT_LONG_UNSIGNED, 1,		"ExifOffset",		"SubIFD Exif offset", NULL },
	/* subIFD follows */
{ 0x829a, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"ExposureTime",		"Exposure time (seconds)", NULL },
{ 0x829d, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"FNumber",		"FNumber", NULL },
{ 0x8822, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"ExposureProgram",	N_("Exposure program"), ExifExposureProgramList },
{ 0x8824, EXIF_FORMAT_STRING, -1,		"SpectralSensitivity",	"Spectral Sensitivity", NULL },
{ 0x8827, EXIF_FORMAT_SHORT_UNSIGNED, -1,	"ISOSpeedRatings",	N_("ISO sensitivity"), NULL },
{ 0x8828, EXIF_FORMAT_UNDEFINED, -1,		"OECF",			"Optoelectric conversion factor", NULL },
{ 0x9000, EXIF_FORMAT_UNDEFINED, 4,		"ExifVersion",		"Exif version", NULL },
{ 0x9003, EXIF_FORMAT_STRING, 20,		"DateTimeOriginal",	N_("Date original"), NULL },
{ 0x9004, EXIF_FORMAT_STRING, 20,		"DateTimeDigitized",	N_("Date digitized"), NULL },
{ 0x9101, EXIF_FORMAT_UNDEFINED, -1,		"ComponentsConfiguration","Pixel format", NULL },
{ 0x9102, EXIF_FORMAT_RATIONAL_UNSIGNED,1,	"CompressedBitsPerPixel","Compression ratio", NULL },
{ 0x9201, EXIF_FORMAT_RATIONAL, 1,		"ShutterSpeedValue",	N_("Shutter speed"), NULL },
{ 0x9202, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"ApertureValue",	N_("Aperture"), NULL },
{ 0x9203, EXIF_FORMAT_RATIONAL, 1,		"BrightnessValue",	"Brightness", NULL },
{ 0x9204, EXIF_FORMAT_RATIONAL, 1,		"ExposureBiasValue",	N_("Exposure bias"), NULL },
{ 0x9205, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"MaxApertureValue",	"Maximum aperture", NULL },
{ 0x9206, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"SubjectDistance",	N_("Subject distance"), NULL },
{ 0x9207, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"MeteringMode",		N_("Metering mode"), ExifMeteringModeList },
{ 0x9208, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"LightSource",		N_("Light source"), ExifLightSourceList },
{ 0x9209, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"Flash",		N_("Flash"), ExifFlashList },
{ 0x920a, EXIF_FORMAT_RATIONAL_UNSIGNED, 1, 	"FocalLength",		N_("Focal length"), NULL },
{ 0x9214, EXIF_FORMAT_SHORT_UNSIGNED, -1,	"SubjectArea",		"Subject area", NULL },
{ 0x927c, EXIF_FORMAT_UNDEFINED, -1,		"MakerNote",		"MakerNote", NULL },
{ 0x9286, EXIF_FORMAT_UNDEFINED, -1, 		"UserComment",		"UserComment", NULL },
{ 0x9290, EXIF_FORMAT_STRING, -1,		"SubsecTime",		"Subsecond time", NULL },
{ 0x9291, EXIF_FORMAT_STRING, -1,		"SubsecTimeOriginal",	"Subsecond time original", NULL },
{ 0x9292, EXIF_FORMAT_STRING, -1,		"SubsecTimeDigitized",	"Subsecond time digitized", NULL },
{ 0xa000, EXIF_FORMAT_UNDEFINED, 4,		"FlashPixVersion",	"FlashPix version", NULL },
{ 0xa001, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"ColorSpace",		"Colorspace", ExifColorSpaceList },
	/* ExifImageWidth, ExifImageHeight can also be unsigned short */
{ 0xa002, EXIF_FORMAT_LONG_UNSIGNED, 1,		"ExifImageWidth",	N_("Width"), NULL },
{ 0xa003, EXIF_FORMAT_LONG_UNSIGNED, 1,		"ExifImageHeight",	N_("Height"), NULL },
{ 0xa004, EXIF_FORMAT_STRING, -1,		"RelatedSoundFile",	"Audio data", NULL },
{ 0xa005, EXIF_FORMAT_LONG_UNSIGNED, 1,		"ExifInteroperabilityOffset", "ExifR98 extension", NULL },
{ 0xa20b, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"FlashEnergy",		"Flash strength", NULL },
{ 0xa20c, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"SpatialFrequencyResponse","Spatial frequency response", NULL },
{ 0xa20e, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"FocalPlaneXResolution", "X Pixel density", NULL },
{ 0xa20f, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"FocalPlaneYResolution", "Y Pixel density", NULL },
{ 0xa210, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"FocalPlaneResolutionUnit", "Pixel density units", ExifUnitList },
{ 0x0214, EXIF_FORMAT_SHORT_UNSIGNED, 2,	"SubjectLocation",	"Subject location", NULL },
{ 0xa215, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"ExposureIndex",	N_("ISO sensitivity"), NULL },
{ 0xa217, EXIF_FORMAT_SHORT_UNSIGNED, -1,	"SensingMethod",	"Sensor type", ExifSensorList },
{ 0xa300, EXIF_FORMAT_UNDEFINED, 1,		"FileSource",		"Source type", ExifSourceList },
{ 0xa301, EXIF_FORMAT_UNDEFINED, 1,		"SceneType",		"Scene type", ExifSceneList },
{ 0xa302, EXIF_FORMAT_UNDEFINED, -1,		"CFAPattern",		"Color filter array pattern", NULL },
	/* tags a4xx were added for Exif 2.2 (not just these - some above, as well) */
{ 0xa401, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"CustomRendered",	"Render process", ExifCustRenderList },
{ 0xa402, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"ExposureMode",		"Exposure mode", ExifExposureModeList },
{ 0xa403, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"WhiteBalance",		"White balance", ExifWhiteBalanceList },
{ 0xa404, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"DigitalZoomRatio",	"Digital zoom ratio", NULL },
{ 0xa405, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"FocalLength35mmFilm",	"Focal length (35mm)", NULL },
{ 0xa406, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"SceneCapturetype",	"Scene capture type", ExifSceneCaptureList },
{ 0xa407, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"GainControl",		"Gain control", ExifGainControlList },
{ 0xa408, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"Contrast",		"Contrast", ExifContrastList },
{ 0xa409, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"Saturation",		"Saturation", ExifSaturationList },
{ 0xa40a, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"Sharpness",		"Sharpness", ExifSharpnessList },
{ 0xa40b, EXIF_FORMAT_UNDEFINED, -1,		"DeviceSettingDescription","Device setting", NULL },
{ 0xa40c, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"SubjectDistanceRange",	"Subject range", ExifSubjectRangeList },
{ 0xa420, EXIF_FORMAT_STRING, -1,		"ImageUniqueID",	"Image serial number", NULL },
	/* place known, but undocumented or lesser used tags here */
{ 0x00fe, EXIF_FORMAT_LONG_UNSIGNED, 1,		"NewSubfileType",	NULL, NULL },
{ 0x00ff, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"SubfileType",		NULL, NULL },
{ 0x012d, EXIF_FORMAT_SHORT_UNSIGNED, 3,	"TransferFunction",	NULL, NULL },
{ 0x013b, EXIF_FORMAT_STRING, -1,		"Artist",		"Artist", NULL },
{ 0x013d, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"Predictor",		NULL, NULL },
{ 0x0142, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"TileWidth",		NULL, NULL },
{ 0x0143, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"TileLength",		NULL, NULL },
{ 0x0144, EXIF_FORMAT_LONG_UNSIGNED, -1,	"TileOffsets",		NULL, NULL },
{ 0x0145, EXIF_FORMAT_SHORT_UNSIGNED, -1,	"TileByteCounts",	NULL, NULL },
{ 0x014a, EXIF_FORMAT_LONG_UNSIGNED, -1,	"SubIFDs",		NULL, NULL },
{ 0x015b, EXIF_FORMAT_UNDEFINED, -1,		"JPEGTables",		NULL, NULL },
{ 0x828d, EXIF_FORMAT_SHORT_UNSIGNED, 2,	"CFARepeatPatternDim",	NULL, NULL },
{ 0x828e, EXIF_FORMAT_BYTE_UNSIGNED, -1,	"CFAPattern",		NULL, NULL },
{ 0x828f, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"BatteryLevel",		NULL, NULL },
{ 0x83bb, EXIF_FORMAT_LONG_UNSIGNED, -1,	"IPTC/NAA",		NULL, NULL },
{ 0x8773, EXIF_FORMAT_UNDEFINED, -1,		"ColorProfile",		NULL, NULL },
{ 0x8825, EXIF_FORMAT_LONG_UNSIGNED, 1,		"GPSInfo",		"SubIFD GPS offset", NULL },
{ 0x8829, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"Interlace",		NULL, NULL },
{ 0x882a, EXIF_FORMAT_SHORT, 1,			"TimeZoneOffset",	NULL, NULL },
{ 0x882b, EXIF_FORMAT_SHORT_UNSIGNED, 1,	"SelfTimerMode",	NULL, NULL },
{ 0x920b, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"FlashEnergy",		NULL, NULL },
{ 0x920c, EXIF_FORMAT_UNDEFINED, -1,		"SpatialFrequencyResponse", NULL, NULL },
{ 0x920d, EXIF_FORMAT_UNDEFINED, -1,		"Noise",		NULL, NULL },
{ 0x9211, EXIF_FORMAT_LONG_UNSIGNED, 1,		"ImageNumber",		NULL, NULL },
{ 0x9212, EXIF_FORMAT_STRING, 1,		"SecurityClassification", NULL, NULL },
{ 0x9213, EXIF_FORMAT_STRING, -1,		"ImageHistory",		NULL, NULL },
{ 0x9215, EXIF_FORMAT_RATIONAL_UNSIGNED, 1,	"ExposureIndex",	NULL, NULL },
{ 0x9216, EXIF_FORMAT_BYTE_UNSIGNED, 4,		"TIFF/EPStandardID",	NULL, NULL },

EXIF_MARKER_LIST_END
};

ExifMarker ExifUnknownMarkersList[] = {
{ 0x0000, EXIF_FORMAT_UNKNOWN, 0,		"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_BYTE_UNSIGNED, -1,	"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_STRING, -1,		"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_SHORT_UNSIGNED, -1,	"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_LONG_UNSIGNED, -1,	"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_RATIONAL_UNSIGNED, -1,	"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_BYTE, -1,			"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_UNDEFINED, -1,		"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_SHORT, -1,		"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_LONG, -1,			"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_RATIONAL, -1,		"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_FLOAT, -1,		"unknown",	NULL, NULL },
{ 0x0000, EXIF_FORMAT_DOUBLE, -1,		"unknown",	NULL, NULL },
};

/* human readable key list */

ExifFormattedText ExifFormattedList[] = {
	{ "fCamera",		N_("Camera") },
	{ "fDateTime",		N_("Date") },
	{ "fShutterSpeed",	N_("Shutter speed") },
	{ "fAperture",		N_("Aperture") },
	{ "fExposureBias",	N_("Exposure bias") },
	{ "fISOSpeedRating",	N_("ISO sensitivity") },
	{ "fFocalLength",	N_("Focal length") },
	{ "fSubjectDistance",	N_("Subject distance") },
	{ "fFlash",		N_("Flash") },
	{ "fResolution",	N_("Resolution") },
	{ NULL, NULL }
};


static const ExifMarker *exif_marker_from_tag(guint16 tag, const ExifMarker *list);

/*
 *-----------------------------------------------------------------------------
 * ExifItem
 *-----------------------------------------------------------------------------
 */

ExifItem *exif_item_new(ExifFormatType format, guint tag,
			guint elements, const ExifMarker *marker)
{
	ExifItem *item;

	item = g_new0(ExifItem, 1);
	item->format = format;
	item->tag = tag;
	item->marker = marker;
	item->elements = elements;
	item->data = NULL;
	item->data_len = 0;

	switch (format)
		{
		case EXIF_FORMAT_UNKNOWN:
			/* unknown, data is NULL */
			return item;
			break;
		case EXIF_FORMAT_BYTE_UNSIGNED:
			item->data_len = sizeof(char) * elements;
			break;
		case EXIF_FORMAT_STRING:
			item->data_len = sizeof(char) * elements;
			break;
		case EXIF_FORMAT_SHORT_UNSIGNED:
			item->data_len = sizeof(guint16) * elements;
			break;
		case EXIF_FORMAT_LONG_UNSIGNED:
			item->data_len = sizeof(guint32) * elements;
			break;
		case EXIF_FORMAT_RATIONAL_UNSIGNED:
			item->data_len = sizeof(ExifRational) * elements;
			break;
		case EXIF_FORMAT_BYTE:
			item->data_len = sizeof(char) * elements;
			break;
		case EXIF_FORMAT_UNDEFINED:
			item->data_len = sizeof(char) * elements;
			break;
		case EXIF_FORMAT_SHORT:
			item->data_len = sizeof(gint16) * elements;
			break;
		case EXIF_FORMAT_LONG:
			item->data_len = sizeof(gint32) * elements;
			break;
		case EXIF_FORMAT_RATIONAL:
			item->data_len = sizeof(ExifRational) * elements;
			break;
		case EXIF_FORMAT_FLOAT:
			item->data_len = sizeof(float) * elements;
			break;
		case EXIF_FORMAT_DOUBLE:
			item->data_len = sizeof(double) * elements;
			break;
		}

	item->data = g_malloc0(item->data_len);

	return item;
}

static void exif_item_free(ExifItem *item)
{
	if (!item) return;

	g_free(item->data);
	g_free(item);
}

const char *exif_item_get_tag_name(ExifItem *item)
{
	if (!item || !item->marker) return NULL;
	return item->marker->key;
}

const char *exif_item_get_description(ExifItem *item)
{
	if (!item || !item->marker) return NULL;
	return _(item->marker->description);
}

const char *exif_item_get_format_name(ExifItem *item, gint brief)
{
	if (!item || !item->marker) return NULL; 
	return (brief) ? ExifFormatList[item->format].short_name : ExifFormatList[item->format].description;
}

static GString *string_append_raw_bytes(GString *string, gpointer data, gint ne)
{
	gint i;

	for (i = 0 ; i < ne; i++)
		{
		unsigned char c = ((char *)data)[i];
		if (c < 32 || c > 127) c = '.';
		g_string_append_printf(string, "%c", c);
		}
	string = g_string_append(string, " : ");
	for (i = 0 ; i < ne; i++)
		{
		const gchar *spacer;
		if (i > 0)
			{
			if (i%8 == 0)
				{
				spacer = " - ";
				}
			else
				{
				spacer = " ";
				}
			}
		else
			{
			spacer = "";
			}
		g_string_append_printf(string, "%s%02x", spacer, ((char *)data)[i]);
		}

	return string;
}

gchar *exif_text_list_find_value(ExifTextList *list, guint value)
{
	gchar *result = NULL;
	gint i;

	i = 0;
	while (!result && list[i].value >= 0)
		{
		if (value == list[i].value) result = g_strdup(_(list[i].description));
		i++;
		}
	if (!result) result = g_strdup_printf("%d (%s)", value, _("unknown"));

	return result;
}

/*
 *-------------------------------------------------------------------
 * byte order utils
 *-------------------------------------------------------------------
 */

/* note: the align_buf is used to avoid alignment issues (on sparc) */

guint16 exif_byte_get_int16(unsigned char *f, ExifByteOrder bo)
{
	guint16 align_buf;

	memcpy(&align_buf, f, sizeof(guint16));

	if (bo == EXIF_BYTE_ORDER_INTEL)
		return GUINT16_FROM_LE(align_buf);
	else
		return GUINT16_FROM_BE(align_buf);
}

guint32 exif_byte_get_int32(unsigned char *f, ExifByteOrder bo)
{
	guint32 align_buf;

	memcpy(&align_buf, f, sizeof(guint32));

	if (bo == EXIF_BYTE_ORDER_INTEL)
		return GUINT32_FROM_LE(align_buf);
	else
		return GUINT32_FROM_BE(align_buf);
}

void exif_byte_put_int16(unsigned char *f, guint16 n, ExifByteOrder bo)
{
	guint16 align_buf;

	if (bo == EXIF_BYTE_ORDER_INTEL)
		{
		align_buf = GUINT16_TO_LE(n);
		}
	else
		{
		align_buf = GUINT16_TO_BE(n);
		}

	memcpy(f, &align_buf, sizeof(guint16));
}

void exif_byte_put_int32(unsigned char *f, guint32 n, ExifByteOrder bo)
{
	guint32 align_buf;

	if (bo == EXIF_BYTE_ORDER_INTEL)
		{
		align_buf = GUINT32_TO_LE(n);
		}
	else
		{
		align_buf = GUINT32_TO_BE(n);
		}

	memcpy(f, &align_buf, sizeof(guint32));
}


/*
 *-------------------------------------------------------------------
 * IFD utils
 *-------------------------------------------------------------------
 */

static const ExifMarker *exif_marker_from_tag(guint16 tag, const ExifMarker *list)
{
	gint i = 0;

	if (!list) return NULL;

	while (list[i].tag != 0 && list[i].tag != tag)
		{
		i++;
		}

	return (list[i].tag == 0 ? NULL : &list[i]);
}

static void rational_from_data(ExifRational *r, void *src, ExifByteOrder bo)
{
	r->num = exif_byte_get_int32(src, bo);
	r->den = exif_byte_get_int32(src + sizeof(guint32), bo);
}

/* src_format and item->format must be compatible
 * and not overrun src or item->data.
 */
void exif_item_copy_data(ExifItem *item, void *src, guint len,
			 ExifFormatType src_format, ExifByteOrder bo)
{
	gint bs;
	gint ne;
	gpointer dest;
	gint i;

	bs = ExifFormatList[item->format].size;
	ne = item->elements;
	dest = item->data;

	if (!dest ||
	    ExifFormatList[src_format].size * ne > len)
		{
		printf("exif tag %s data size mismatch\n", exif_item_get_tag_name(item));
		return;
		}

	switch (item->format)
		{
		case EXIF_FORMAT_UNKNOWN:
			break;
		case EXIF_FORMAT_BYTE_UNSIGNED:
		case EXIF_FORMAT_BYTE:
		case EXIF_FORMAT_UNDEFINED:
			memcpy(dest, src, len);
			break;
		case EXIF_FORMAT_STRING:
			memcpy(dest, src, len);
			/* string is NULL terminated, make sure this is true */
			if (((char *)dest)[len - 1] != '\0') ((char *)dest)[len - 1] = '\0';
			break;
		case EXIF_FORMAT_SHORT_UNSIGNED:
		case EXIF_FORMAT_SHORT:
			for (i = 0; i < ne; i++)
				{
				((guint16 *)dest)[i] = exif_byte_get_int16(src + i * bs, bo);
				}
			break;
		case EXIF_FORMAT_LONG_UNSIGNED:
		case EXIF_FORMAT_LONG:
			if (src_format == EXIF_FORMAT_SHORT_UNSIGNED ||
			    src_format == EXIF_FORMAT_SHORT)
				{
				/* a short fits into a long, so allow it */
				gint ss;

				ss = ExifFormatList[src_format].size;
				for (i = 0; i < ne; i++)
					{
					((gint32 *)dest)[i] =
						(gint32)exif_byte_get_int16(src + i * ss, bo);
					}
				}
			else
				{
				for (i = 0; i < ne; i++)
					{
					((gint32 *)dest)[i] =
						exif_byte_get_int32(src + i * bs, bo);
					}
				}
			break;
		case EXIF_FORMAT_RATIONAL_UNSIGNED:
		case EXIF_FORMAT_RATIONAL:
			for (i = 0; i < ne; i++)
				{
				rational_from_data(&((ExifRational *)dest)[i], src + i * bs, bo);
				}
			break;
		case EXIF_FORMAT_FLOAT:
			for (i = 0; i < ne; i++)
				{
				((float *)dest)[i] = exif_byte_get_int32(src + i * bs, bo);
				}
			break;
		case EXIF_FORMAT_DOUBLE:
			for (i = 0; i < ne; i++)
				{
				ExifRational r;

				rational_from_data(&r, src + i * bs, bo);
				if (r.den) ((double *)dest)[i] = (double)r.num / r.den;
				}
			break;
		}
}

static gint exif_parse_IFD_entry(ExifData *exif, unsigned char *tiff, guint offset,
				 guint size, ExifByteOrder bo,
				 gint level,
				 const ExifMarker *list)
{
	guint tag;
	guint format;
	guint count;
	guint data_val;
	guint data_offset;
	guint data_length;
	const ExifMarker *marker;
	ExifItem *item;

	tag = exif_byte_get_int16(tiff + offset + EXIF_TIFD_OFFSET_TAG, bo);
	format = exif_byte_get_int16(tiff + offset + EXIF_TIFD_OFFSET_FORMAT, bo);
	count = exif_byte_get_int32(tiff + offset + EXIF_TIFD_OFFSET_COUNT, bo);
	data_val = exif_byte_get_int32(tiff + offset + EXIF_TIFD_OFFSET_DATA, bo);

	/* Check tag type. If it does not match, either the format is wrong,
	 * either it is a unknown tag; so it is not really an error.
	 */
	marker = exif_marker_from_tag(tag, list);
	if (!marker)
		{
		if (format >= EXIF_FORMAT_COUNT)
			{
			printf("warning: exif tag 0x%4x has invalid format %d\n", tag, format);
			return 0;
			}
		/* allow non recognized tags to be displayed */
		marker = &ExifUnknownMarkersList[format];
		}
	if (marker->format != format)
		{
		/* Some cameras got mixed up signed/unsigned_rational
		 * eg KODAK DC4800 on object_distance tag
		 *
		 * FIXME: what exactly is this test trying to do?
		 * ok, so this test is to allow the case of swapped signed/unsigned mismatch to leak through?
		 */
		if (!(marker->format == EXIF_FORMAT_RATIONAL_UNSIGNED && format == EXIF_FORMAT_RATIONAL) &&
		    !(marker->format == EXIF_FORMAT_RATIONAL && format == EXIF_FORMAT_RATIONAL_UNSIGNED) &&
			/* short fits into a long so allow this mismatch
			 * as well (some tags allowed to be unsigned short _or_ unsigned long)
			 */
		    !(marker->format == EXIF_FORMAT_LONG_UNSIGNED && format == EXIF_FORMAT_SHORT_UNSIGNED) )
			{
			if (format < EXIF_FORMAT_COUNT)
				{
				printf("warning: exif tag %s format mismatch, found %s exif spec requests %s\n",
					marker->key, ExifFormatList[format].short_name,
					ExifFormatList[marker->format].short_name);
				}
			else
				{
				printf("warning: exif tag %s format mismatch, found unknown id %d exif spec requests %d (%s)\n",
					marker->key, format, marker->format,
					ExifFormatList[marker->format].short_name);
				}
			return 0;
			}
		}

	/* Where is the data, is it available?
	 */
	if (marker->components > 0 && marker->components != count)
		{
		printf("warning: exif tag %s has %d elements, exif spec requests %d\n",
			marker->key, count, marker->components);
		}

	/* guard against an integer overflow in the data_length computation:
	 * count is attacker-controlled and read directly from the file, so a
	 * large value could wrap size * count and slip past the bounds test
	 * below, leading to an out of bounds access in exif_item_copy_data().
	 */
	if (ExifFormatList[marker->format].size != 0 &&
	    count > (G_MAXUINT / ExifFormatList[marker->format].size))
		{
		printf("warning: exif tag %s has invalid element count %u, ignored.\n", marker->key, count);
		return -1;
		}

	data_length = ExifFormatList[marker->format].size * count;
	if (data_length > 4)
		{
		data_offset = data_val;
		/* use subtraction (data_offset, data_length are both bounded by
		 * the guard above and 32 bits) to avoid a wrap in the addition.
		 */
		if (data_offset > size || size - data_offset < data_length)
			{
			printf("warning: exif tag %s data will overrun end of file, ignored.\n", marker->key);
			return -1;
			}
		}
	else
		{
		data_offset = offset + EXIF_TIFD_OFFSET_DATA;
		}

	item = exif_item_new(marker->format, tag, count, marker);
	exif_item_copy_data(item, tiff + data_offset, data_length, format, bo);
	exif->items = g_list_prepend(exif->items, item);

	if (list == ExifKnownMarkersList)
		{
		switch (item->tag)
			{
			case TAG_EXIFOFFSET:
				exif_parse_IFD_table(exif, tiff, data_val, size, bo, level + 1, list);
				break;
			case TAG_EXIFMAKERNOTE:
				format_exif_makernote_parse(exif, tiff, data_val, size, bo);
				break;
			}
		}

	return 0;
}

gint exif_parse_IFD_table(ExifData *exif,
			  unsigned char *tiff, guint offset,
			  guint size, ExifByteOrder bo,
			  gint level,
			  const ExifMarker *list)
{
	guint count;
	guint i;

	/* limit damage from infinite loops */
	if (level > EXIF_TIFF_MAX_LEVELS) return -1;

	/* We should be able to read number of entries in IFD0)
	 * offset is attacker-controlled (sub-IFD / makernote pointers), so all
	 * of these range tests are written as subtractions to avoid a wrap in
	 * the addition that could let an out of range offset slip through.
	 */
	if (offset > size || size - offset < 2) return -1;

	count = exif_byte_get_int16(tiff + offset, bo);
	offset += 2;

	/* Entries and next IFD offset must be readable */
	if (size - offset < (guint)count * EXIF_TIFD_SIZE ||
	    size - offset - (guint)count * EXIF_TIFD_SIZE < 4) return -1;

	for (i = 0; i < count; i++)
		{
		exif_parse_IFD_entry(exif, tiff, offset + i * EXIF_TIFD_SIZE, size, bo, level, list);
		}

	return 0;
}

/*
 *-------------------------------------------------------------------
 * file formats
 *-------------------------------------------------------------------
 */

gint exif_tiff_directory_offset(unsigned char *data, const guint len,
				guint *offset, ExifByteOrder *bo)
{
	if (len < 8) return FALSE;

	if (memcmp(data, "II", 2) == 0)
		{
		*bo = EXIF_BYTE_ORDER_INTEL;
		}
	else if (memcmp(data, "MM", 2) == 0)
		{
		*bo = EXIF_BYTE_ORDER_MOTOROLA;
		}
	else
		{
		return FALSE;
		}

	if (exif_byte_get_int16(data + 2, *bo) != 0x002A)
		{
		return FALSE;
		}

	*offset = exif_byte_get_int32(data + 4, *bo);

	return (*offset < len);
}

gint exif_tiff_parse(ExifData *exif, unsigned char *tiff, guint size, ExifMarker *list)
{
	ExifByteOrder bo;
	guint offset;

	if (!exif_tiff_directory_offset(tiff, size, &offset, &bo)) return -1;

	return exif_parse_IFD_table(exif, tiff, offset, size, bo, 0, list);
}

/*
 *-------------------------------------------------------------------
 * jpeg marker utils
 *-------------------------------------------------------------------
 */

#define JPEG_MARKER		0xFF
#define JPEG_MARKER_SOI		0xD8
#define JPEG_MARKER_EOI		0xD9
#define JPEG_MARKER_APP1	0xE1
#define JPEG_MARKER_APP2	0xE2

/* jpeg container format:
     all data markers start with 0XFF
     2 byte long file start and end markers: 0xFFD8(SOI) and 0XFFD9(EOI)
     4 byte long data segment markers in format: 0xFFTTSSSSNNN...
       FF:   1 byte standard marker identifier
       TT:   1 byte data type
       SSSS: 2 bytes in Motorola byte alignment for length of the data.
             This value includes these 2 bytes in the count, making actual
             length of NN... == SSSS - 2.
       NNN.: the data in this segment
 */

static gint exif_jpeg_segment_find(unsigned char *data, guint size,
				   guchar app_marker, const gchar *magic, guint magic_len,
				   guint *seg_offset, guint *seg_length)
{
	guint offset = 0;

	while (offset + 4 < size && data[offset] == JPEG_MARKER)
		{
		guchar marker;
		guint length = 2;

		marker = data[offset + 1];
		if (marker == JPEG_MARKER_EOI) return FALSE;
		if (marker != JPEG_MARKER_SOI)
			{
			length += exif_byte_get_int16(data + offset + 2, EXIF_BYTE_ORDER_MOTOROLA);
			}

		/* the same marker may be used for other data too, so keep
		 * looking when the magic does not match
		 */
		if (marker == app_marker &&
		    length < size - offset &&
		    length >= 4 + magic_len &&
		    memcmp(data + offset + 4, magic, magic_len) == 0)
			{
			*seg_offset = offset + 4;
			*seg_length = length - 4;
			return TRUE;
			}

		offset += length;
		}

	return FALSE;
}

static ExifMarker color_marker = { 0x8773, EXIF_FORMAT_UNDEFINED, -1, "ColorProfile", NULL, NULL };

/* takes ownership of data, which must be allocated with g_malloc() */
static void exif_add_color_profile(ExifData *exif, unsigned char *data, guint len)
{
	ExifItem *item;

	item = exif_item_new(color_marker.format, color_marker.tag, 1, &color_marker);
	g_free(item->data);
	item->data = data;
	item->elements = len;
	item->data_len = len;
	exif->items = g_list_prepend(exif->items, item);
}

static gint exif_jpeg_parse_color(ExifData *exif, unsigned char *data, guint size)
{
	guint start = 0;
	guint seg_offset = 0;
	guint seg_length = 0;
	guint chunk_offset[255];
	guint chunk_length[255];
	guint chunk_count = 0;

	/* For jpeg/jfif, ICC color profile data can be in more than one segment.
	   the data is in APP2 data segments that start with "ICC_PROFILE\x00\xNN\xTT"
	   NN = segment number for data
	   TT = total number of ICC segments (TT in each ICC segment should match)
	 */

	while (exif_jpeg_segment_find(data + start,
				      size - start,
				      JPEG_MARKER_APP2,
				      "ICC_PROFILE\x00", 12,
				      &seg_offset, &seg_length))
		{
		guchar chunk_num;
		guchar chunk_tot;

		/* the offset returned is relative to where the search began */
		seg_offset += start;
		start = seg_offset + seg_length;

		if (seg_length < 14) return FALSE;

		chunk_num = data[seg_offset + 12];
		chunk_tot = data[seg_offset + 13];

		if (chunk_num == 0 || chunk_tot == 0) return FALSE;

		if (chunk_count == 0)
			{
			guint i;

			chunk_count = (guint)chunk_tot;
			for (i = 0; i < chunk_count; i++) chunk_offset[i] = 0;
			for (i = 0; i < chunk_count; i++) chunk_length[i] = 0;
			}

		if (chunk_tot != chunk_count ||
		    chunk_num > chunk_count) return FALSE;

		chunk_num--;
		chunk_offset[chunk_num] = seg_offset + 14;
		chunk_length[chunk_num] = seg_length - 14;
		}

	if (chunk_count > 0)
		{
		unsigned char *cp_data;
		guint cp_length = 0;
		guint cp_offset;
		guint i;

		for (i = 0; i < chunk_count; i++) cp_length += chunk_length[i];
		cp_data = g_malloc(cp_length);

		cp_offset = 0;
		for (i = 0; i < chunk_count; i++)
			{
			if (chunk_offset[i] == 0)
				{
				/* error, we never saw this chunk */
				g_free(cp_data);
				return FALSE;
				}
			/* append each chunk at its running offset; the original
			 * code always wrote to the start of cp_data, corrupting
			 * any profile that spanned more than one APP2 segment.
			 */
			memcpy(cp_data + cp_offset, data + chunk_offset[i], chunk_length[i]);
			cp_offset += chunk_length[i];
			}

		exif_add_color_profile(exif, cp_data, cp_length);

		return TRUE;
		}

	return FALSE;
}

static gint exif_jpeg_parse(ExifData *exif,
			    unsigned char *data, guint size,
			    ExifMarker *list, gint parse_color)
{
	guint seg_offset = 0;
	guint seg_length = 0;
	gint res = -1;

	if (size < 4 ||
	    memcmp(data, "\xFF\xD8", 2) != 0)
		{
		return -2;
		}

	if (exif_jpeg_segment_find(data, size, JPEG_MARKER_APP1,
				   "Exif\x00\x00", 6,
				   &seg_offset, &seg_length))
		{
		res = exif_tiff_parse(exif, data + seg_offset + 6, seg_length - 6, list);
		}

	if (parse_color &&
	    exif_jpeg_parse_color(exif, data, size))
		{
		res = 0;
		}

	return res;
}


/*
 *-------------------------------------------------------------------
 * webp, png, avif and heic containers
 *-------------------------------------------------------------------
 */

/* the exif data is a tiff structure, some writers put the jpeg header in front */
static gint exif_container_parse_exif(ExifData *exif, unsigned char *data, guint size,
				      ExifMarker *list)
{
	if (size > 6 && memcmp(data, "Exif\x00\x00", 6) == 0)
		{
		data += 6;
		size -= 6;
		}

	return exif_tiff_parse(exif, data, size, list);
}

/* webp container format (RIFF):
     12 byte header: "RIFF", 4 byte file size, "WEBP"
     chunks: 4 byte type, 4 byte data length (Intel byte order), data,
             and a padding byte when the length is odd
     "EXIF" holds the exif data, "ICCP" the color profile
 */
static gint exif_webp_parse(ExifData *exif, unsigned char *data, guint size,
			    ExifMarker *list, gint parse_color)
{
	guint offset = 12;
	gint have_exif = FALSE;
	gint have_color = FALSE;

	if (size < 12 ||
	    memcmp(data, "RIFF", 4) != 0 ||
	    memcmp(data + 8, "WEBP", 4) != 0)
		{
		return -2;
		}

	while (exif_range_ok(size, offset, 8))
		{
		unsigned char *type = data + offset;
		guint length;

		length = exif_byte_get_int32(data + offset + 4, EXIF_BYTE_ORDER_INTEL);
		offset += 8;
		if (!exif_range_ok(size, offset, length)) break;

		if (!have_exif && memcmp(type, "EXIF", 4) == 0)
			{
			have_exif = (exif_container_parse_exif(exif, data + offset, length, list) == 0);
			}
		else if (parse_color && !have_color && length > 0 && memcmp(type, "ICCP", 4) == 0)
			{
			unsigned char *profile;

			profile = g_malloc(length);
			memcpy(profile, data + offset, length);
			exif_add_color_profile(exif, profile, length);
			have_color = TRUE;
			}

		offset += length;
		if ((length & 1) && offset < size) offset++;
		}

	return (have_exif || have_color) ? 0 : -1;
}

/* refuse to unpack or copy more than this, real data is much smaller */
#define EXIF_CONTAINER_DATA_MAX (16 * 1024 * 1024)

/* returns unpacked zlib data, or NULL when it is damaged or too large */
static unsigned char *exif_png_inflate(unsigned char *data, guint size, guint *out_len)
{
	GConverter *converter;
	GByteArray *out;
	guchar buf[8192];
	gint done = FALSE;

	converter = G_CONVERTER(g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_ZLIB));
	out = g_byte_array_new();

	while (!done)
		{
		GConverterResult result;
		gsize bytes_read = 0;
		gsize bytes_written = 0;

		result = g_converter_convert(converter, data, size, buf, sizeof(buf),
					     G_CONVERTER_INPUT_AT_END,
					     &bytes_read, &bytes_written, NULL);
		if (result == G_CONVERTER_ERROR ||
		    out->len + bytes_written > EXIF_CONTAINER_DATA_MAX) break;

		g_byte_array_append(out, buf, bytes_written);
		data += bytes_read;
		size -= bytes_read;

		if (result == G_CONVERTER_FINISHED) done = TRUE;
		else if (bytes_read == 0 && bytes_written == 0) break;
		}

	g_object_unref(converter);

	if (!done || out->len == 0)
		{
		g_byte_array_free(out, TRUE);
		return NULL;
		}

	*out_len = out->len;
	return g_byte_array_free(out, FALSE);
}

/* Older ImageMagick versions (and tools that copied them) store exif data in a
 * png text chunk named "Raw profile type exif" or "Raw profile type APP1". The
 * text is a newline, the profile name, a newline, the length in decimal, a
 * newline, and then the data as hex digits broken into lines.
 */
static gint exif_png_parse_raw_profile(ExifData *exif, unsigned char *text, guint size,
				       ExifMarker *list)
{
	unsigned char *data;
	guint length = 0;
	guint count = 0;
	guint i = 0;
	gint res = -1;

	while (i < size && g_ascii_isspace(text[i])) i++;
	while (i < size && text[i] != '\n') i++;
	while (i < size && g_ascii_isspace(text[i])) i++;

	while (i < size && g_ascii_isdigit(text[i]))
		{
		length = length * 10 + g_ascii_digit_value(text[i]);
		if (length > size) return -1;
		i++;
		}
	if (length == 0) return -1;

	data = g_malloc0(length);
	while (i < size && count < length * 2)
		{
		if (!g_ascii_isspace(text[i]))
			{
			gint digit;

			digit = g_ascii_xdigit_value(text[i]);
			if (digit < 0) break;
			data[count / 2] = (data[count / 2] << 4) | digit;
			count++;
			}
		i++;
		}

	if (count == length * 2) res = exif_container_parse_exif(exif, data, length, list);

	g_free(data);
	return res;
}

/* png text chunks, data starts with the keyword and 0x00, followed by
     tEXt: the text
     zTXt: compression method (always 0x00), zlib compressed text
     iTXt: compression flag, compression method, language, 0x00,
           translated keyword, 0x00, text (zlib compressed when the flag is set)
 */
static gint exif_png_parse_text(ExifData *exif, unsigned char *type,
				unsigned char *data, guint size, ExifMarker *list)
{
	static const gchar *names[] = { "Raw profile type exif", "Raw profile type APP1", NULL };
	gint compressed = FALSE;
	gint i;

	for (i = 0; names[i]; i++)
		{
		guint l = strlen(names[i]) + 1;

		if (size > l && memcmp(data, names[i], l) == 0)
			{
			data += l;
			size -= l;
			break;
			}
		}
	if (!names[i]) return -1;

	if (memcmp(type, "zTXt", 4) == 0)
		{
		if (size < 1 || data[0] != 0) return -1;
		compressed = TRUE;
		data++;
		size--;
		}
	else if (memcmp(type, "iTXt", 4) == 0)
		{
		if (size < 2 || data[1] != 0) return -1;
		compressed = (data[0] != 0);
		data += 2;
		size -= 2;

		for (i = 0; i < 2; i++)
			{
			unsigned char *end;

			end = memchr(data, 0, size);
			if (!end) return -1;
			size -= (end - data) + 1;
			data = end + 1;
			}
		}

	if (compressed)
		{
		unsigned char *text;
		guint text_len = 0;
		gint res;

		text = exif_png_inflate(data, size, &text_len);
		if (!text) return -1;

		res = exif_png_parse_raw_profile(exif, text, text_len, list);
		g_free(text);
		return res;
		}

	return exif_png_parse_raw_profile(exif, data, size, list);
}

/* png container format:
     8 byte signature
     chunks: 4 byte data length (Motorola byte order), 4 byte type, data, 4 byte crc
     "eXIf" holds the exif data
     "iCCP" the color profile: name (1 to 79 bytes), 0x00, compression method
            (always 0x00), zlib compressed profile
     "tEXt", "zTXt", "iTXt" may hold exif data from older ImageMagick versions
 */
static gint exif_png_parse(ExifData *exif, unsigned char *data, guint size,
			   ExifMarker *list, gint parse_color)
{
	guint offset = 8;
	gint have_exif = FALSE;
	gint have_color = FALSE;

	if (size < 8 ||
	    memcmp(data, "\x89PNG\r\n\x1a\n", 8) != 0)
		{
		return -2;
		}

	while (exif_range_ok(size, offset, 12))
		{
		unsigned char *type = data + offset + 4;
		guint length;

		length = exif_byte_get_int32(data + offset, EXIF_BYTE_ORDER_MOTOROLA);
		offset += 8;
		if (!exif_range_ok(size - 4, offset, length)) break;

		if (memcmp(type, "IEND", 4) == 0) break;

		if (!have_exif && memcmp(type, "eXIf", 4) == 0)
			{
			have_exif = (exif_container_parse_exif(exif, data + offset, length, list) == 0);
			}
		else if (!have_exif &&
			 (memcmp(type, "tEXt", 4) == 0 ||
			  memcmp(type, "zTXt", 4) == 0 ||
			  memcmp(type, "iTXt", 4) == 0))
			{
			have_exif = (exif_png_parse_text(exif, type, data + offset, length, list) == 0);
			}
		else if (parse_color && !have_color && memcmp(type, "iCCP", 4) == 0)
			{
			unsigned char *end;

			end = memchr(data + offset, 0, MIN(length, 80));
			if (end && (guint)(end - (data + offset)) + 2 < length && end[1] == 0)
				{
				unsigned char *profile;
				guint start;
				guint profile_len = 0;

				start = (end - (data + offset)) + 2;
				profile = exif_png_inflate(data + offset + start, length - start,
							   &profile_len);
				if (profile)
					{
					exif_add_color_profile(exif, profile, profile_len);
					have_color = TRUE;
					}
				}
			}

		offset += length + 4;
		}

	return (have_exif || have_color) ? 0 : -1;
}


/* avif and heic container format (ISO base media file format):
     boxes: 4 byte length including this header, 4 byte type, data. A length
            of 1 means an 8 byte length follows the type, 0 means the box
            goes on to the end. All values are in Motorola byte order.
            Some boxes ("full" boxes) begin with a 1 byte version and
            3 bytes of flags.
     the boxes used here are nested like this:
       ftyp                file type
       meta (full)
         pitm (full)       number of the main image
         iprp
           ipco            list of properties, "colr" is the color one
           ipma (full)     which properties belong to which image
         iinf (full)
           infe (full)     type of each item, "Exif" is the exif data
         iref (full)       "cdsc" tells which image that data describes
         iloc (full)       where the data of each item is
         idat              may hold the data of small items
 */
typedef struct _ExifBox ExifBox;
struct _ExifBox
{
	unsigned char *type;
	unsigned char *data;
	guint size;
};

/* gets the box at offset, and moves offset to the next one */
static gint exif_box_next(unsigned char *data, guint size, guint *offset, ExifBox *box)
{
	guint header = 8;
	guint length;

	if (!exif_range_ok(size, *offset, header)) return FALSE;

	length = exif_byte_get_int32(data + *offset, EXIF_BYTE_ORDER_MOTOROLA);
	if (length == 0)
		{
		length = size - *offset;
		}
	else if (length == 1)
		{
		header = 16;
		if (!exif_range_ok(size, *offset, header)) return FALSE;
		if (exif_byte_get_int32(data + *offset + 8, EXIF_BYTE_ORDER_MOTOROLA) != 0) return FALSE;
		length = exif_byte_get_int32(data + *offset + 12, EXIF_BYTE_ORDER_MOTOROLA);
		}

	if (length < header || !exif_range_ok(size, *offset, length)) return FALSE;

	box->type = data + *offset + 4;
	box->data = data + *offset + header;
	box->size = length - header;

	*offset += length;
	return TRUE;
}

static gint exif_box_find(unsigned char *data, guint size, const gchar *type, ExifBox *box)
{
	guint offset = 0;

	while (exif_box_next(data, size, &offset, box))
		{
		if (memcmp(box->type, type, 4) == 0) return TRUE;
		}

	return FALSE;
}

/* property numbers start at 1 */
static gint exif_heif_property(ExifBox *ipco, guint n, ExifBox *box)
{
	guint offset = 0;

	while (n > 0 && exif_box_next(ipco->data, ipco->size, &offset, box))
		{
		n--;
		if (n == 0) return TRUE;
		}

	return FALSE;
}

static gint exif_heif_is_profile(ExifBox *box)
{
	return (memcmp(box->type, "colr", 4) == 0 &&
		box->size > 4 &&
		(memcmp(box->data, "prof", 4) == 0 || memcmp(box->data, "rICC", 4) == 0));
}

/* the properties of an image that matter here, data is NULL when missing */
typedef struct _ExifHeifImage ExifHeifImage;
struct _ExifHeifImage
{
	ExifBox icc;	/* color profile */
	ExifBox nclx;	/* color space given as code points */
	ExifBox clli;	/* content light level */
	ExifBox mdcv;	/* properties of the display it was made on */
};

static void exif_heif_add_property(ExifHeifImage *image, ExifBox *box)
{
	if (exif_heif_is_profile(box))
		{
		if (!image->icc.data) image->icc = *box;
		}
	else if (memcmp(box->type, "colr", 4) == 0)
		{
		if (box->size >= 8 && memcmp(box->data, "nclx", 4) == 0) image->nclx = *box;
		}
	else if (memcmp(box->type, "clli", 4) == 0)
		{
		if (box->size >= 4) image->clli = *box;
		}
	else if (memcmp(box->type, "mdcv", 4) == 0)
		{
		if (box->size >= 24) image->mdcv = *box;
		}
}

/* looks for image id in one ipma box, returns TRUE when it was there */
static gint exif_heif_find_image(ExifBox *ipma, ExifBox *ipco, guint32 id, ExifHeifImage *image)
{
	unsigned char *p = ipma->data;
	guint size = ipma->size;
	guint offset = 8;
	guint32 entries;
	guint id_size;
	guint index_size;

	if (size < 8) return FALSE;

	id_size = (p[0] < 1) ? 2 : 4;
	index_size = (p[3] & 1) ? 2 : 1;
	entries = exif_byte_get_int32(p + 4, EXIF_BYTE_ORDER_MOTOROLA);

	while (entries > 0 && exif_range_ok(size, offset, id_size + 1))
		{
		guint32 entry_id;
		guint count;
		guint i;

		entry_id = (id_size == 2) ?
				exif_byte_get_int16(p + offset, EXIF_BYTE_ORDER_MOTOROLA) :
				exif_byte_get_int32(p + offset, EXIF_BYTE_ORDER_MOTOROLA);
		offset += id_size;
		count = p[offset];
		offset++;

		if (!exif_range_ok(size, offset, count * index_size)) return FALSE;

		if (entry_id == id)
			{
			for (i = 0; i < count; i++)
				{
				ExifBox box;
				guint n;

				/* the highest bit only tells if the property is essential */
				n = (index_size == 2) ?
					exif_byte_get_int16(p + offset + i * 2, EXIF_BYTE_ORDER_MOTOROLA) & 0x7fff :
					p[offset + i] & 0x7f;

				if (exif_heif_property(ipco, n, &box)) exif_heif_add_property(image, &box);
				}

			/* an image is only listed once */
			return TRUE;
			}

		offset += count * index_size;
		entries--;
		}

	return FALSE;
}

/* finds the first tile that image id is built from */
static gint exif_heif_find_tile(ExifBox *meta, guint32 id, guint32 *tile)
{
	ExifBox iref;
	ExifBox ref;
	guint offset = 4;
	gint wide;

	if (!exif_box_find(meta->data, meta->size, "iref", &iref) || iref.size < 4) return FALSE;
	wide = (iref.data[0] != 0);

	while (exif_box_next(iref.data, iref.size, &offset, &ref))
		{
		if (memcmp(ref.type, "dimg", 4) != 0) continue;

		/* from which item, number of items, items */
		if (wide)
			{
			if (ref.size >= 10 &&
			    exif_byte_get_int32(ref.data, EXIF_BYTE_ORDER_MOTOROLA) == id &&
			    exif_byte_get_int16(ref.data + 4, EXIF_BYTE_ORDER_MOTOROLA) > 0)
				{
				*tile = exif_byte_get_int32(ref.data + 6, EXIF_BYTE_ORDER_MOTOROLA);
				return TRUE;
				}
			}
		else if (ref.size >= 6 &&
			 exif_byte_get_int16(ref.data, EXIF_BYTE_ORDER_MOTOROLA) == id &&
			 exif_byte_get_int16(ref.data + 2, EXIF_BYTE_ORDER_MOTOROLA) > 0)
			{
			*tile = exif_byte_get_int16(ref.data + 4, EXIF_BYTE_ORDER_MOTOROLA);
			return TRUE;
			}
		}

	return FALSE;
}

static void exif_heif_get_properties(ExifBox *iprp, ExifBox *ipco, guint32 id, ExifHeifImage *image)
{
	ExifBox box;
	guint offset = 0;

	while (exif_box_next(iprp->data, iprp->size, &offset, &box))
		{
		if (memcmp(box.type, "ipma", 4) == 0 &&
		    exif_heif_find_image(&box, ipco, id, image)) return;
		}
}

/* finds the main image and its properties, meta is without version and flags */
static gint exif_heif_open(unsigned char *data, guint size, ExifBox *meta,
			   guint32 *id, ExifHeifImage *image)
{
	ExifBox iprp;
	ExifBox ipco;
	ExifBox box;
	guint32 tile;

	memset(image, 0, sizeof(*image));

	if (!exif_box_find(data, size, "meta", meta) || meta->size < 4) return FALSE;
	meta->data += 4;
	meta->size -= 4;

	if (!exif_box_find(meta->data, meta->size, "pitm", &box) || box.size < 6) return FALSE;
	if (box.data[0] == 0)
		{
		*id = exif_byte_get_int16(box.data + 4, EXIF_BYTE_ORDER_MOTOROLA);
		}
	else
		{
		if (box.size < 8) return FALSE;
		*id = exif_byte_get_int32(box.data + 4, EXIF_BYTE_ORDER_MOTOROLA);
		}

	if (!exif_box_find(meta->data, meta->size, "iprp", &iprp) ||
	    !exif_box_find(iprp.data, iprp.size, "ipco", &ipco)) return TRUE;

	exif_heif_get_properties(&iprp, &ipco, *id, image);

	/* Large images are built from tiles, and some cameras only describe the
	 * color of the tiles.
	 */
	if (!image->icc.data && !image->nclx.data &&
	    exif_heif_find_tile(meta, *id, &tile))
		{
		exif_heif_get_properties(&iprp, &ipco, tile, image);
		}

	return TRUE;
}

/* fills in info and returns TRUE when the image is HDR */
static gint exif_heif_hdr(ExifHeifImage *image, HdrInfo *info)
{
	if (!image->nclx.data) return FALSE;

	info->primaries = exif_byte_get_int16(image->nclx.data + 4, EXIF_BYTE_ORDER_MOTOROLA);
	info->transfer = exif_byte_get_int16(image->nclx.data + 6, EXIF_BYTE_ORDER_MOTOROLA);
	info->peak = 0.0;

	if (!hdr_transfer_is_hdr(info->transfer)) return FALSE;

	/* the brightest pixel, or else what the display could show */
	if (image->clli.data)
		{
		info->peak = exif_byte_get_int16(image->clli.data, EXIF_BYTE_ORDER_MOTOROLA);
		}
	if (info->peak <= 0.0 && image->mdcv.data)
		{
		info->peak = exif_byte_get_int32(image->mdcv.data + 16, EXIF_BYTE_ORDER_MOTOROLA) / 10000.0;
		}

	return TRUE;
}

static gint exif_heif_parse_color(ExifData *exif, ExifHeifImage *image)
{
	HdrInfo hdr;
	guchar *profile = NULL;
	guint length = 0;

	if (exif_heif_hdr(image, &hdr))
		{
		/* the image loader has converted it to sRGB, see image-load.c */
		profile = color_cicp_to_icc(1, 13, &length);
		}
	else if (image->icc.data)
		{
		length = image->icc.size - 4;
		profile = g_malloc(length);
		memcpy(profile, image->icc.data + 4, length);
		}
	else if (image->nclx.data)
		{
		profile = color_cicp_to_icc(exif_byte_get_int16(image->nclx.data + 4, EXIF_BYTE_ORDER_MOTOROLA),
					    exif_byte_get_int16(image->nclx.data + 6, EXIF_BYTE_ORDER_MOTOROLA),
					    &length);
		}

	if (!profile) return FALSE;

	exif_add_color_profile(exif, profile, length);
	return TRUE;
}

/* reads a number of 0, 2, 4 or 8 bytes and moves offset past it */
static gint exif_heif_number(ExifBox *box, guint *offset, guint bytes, guint *value)
{
	unsigned char *p;

	if (!exif_range_ok(box->size, *offset, bytes)) return FALSE;
	p = box->data + *offset;
	*offset += bytes;

	switch (bytes)
		{
		case 0:
			*value = 0;
			break;
		case 2:
			*value = exif_byte_get_int16(p, EXIF_BYTE_ORDER_MOTOROLA);
			break;
		case 4:
			*value = exif_byte_get_int32(p, EXIF_BYTE_ORDER_MOTOROLA);
			break;
		case 8:
			/* files are never this large here */
			if (exif_byte_get_int32(p, EXIF_BYTE_ORDER_MOTOROLA) != 0) return FALSE;
			*value = exif_byte_get_int32(p + 4, EXIF_BYTE_ORDER_MOTOROLA);
			break;
		default:
			return FALSE;
		}

	return TRUE;
}

/* TRUE when item id holds data that describes the image */
static gint exif_heif_describes(ExifBox *meta, guint32 id, guint32 image)
{
	ExifBox iref;
	ExifBox ref;
	guint offset = 4;
	guint id_size;

	if (!exif_box_find(meta->data, meta->size, "iref", &iref) || iref.size < 4) return FALSE;
	id_size = (iref.data[0] == 0) ? 2 : 4;

	while (exif_box_next(iref.data, iref.size, &offset, &ref))
		{
		guint p = 0;
		guint from, count, to;

		if (memcmp(ref.type, "cdsc", 4) != 0 ||
		    !exif_heif_number(&ref, &p, id_size, &from) ||
		    !exif_heif_number(&ref, &p, 2, &count) ||
		    from != id) continue;

		while (count > 0 && exif_heif_number(&ref, &p, id_size, &to))
			{
			if (to == image) return TRUE;
			count--;
			}
		}

	return FALSE;
}

/* number of exif items to look at, real files have one or two */
#define EXIF_HEIF_ITEMS_MAX 64

/* finds the exif item of the image, or the first one if none says so */
static gint exif_heif_find_exif(ExifBox *meta, guint32 image, guint32 *id)
{
	ExifBox iinf;
	ExifBox infe;
	guint offset;
	guint count = 0;
	gint found = FALSE;

	if (!exif_box_find(meta->data, meta->size, "iinf", &iinf) || iinf.size < 4) return FALSE;

	/* version and flags, then the number of entries */
	offset = (iinf.data[0] == 0) ? 6 : 8;

	while (count < EXIF_HEIF_ITEMS_MAX && exif_box_next(iinf.data, iinf.size, &offset, &infe))
		{
		guint p = 4;
		guint n;
		guint protection;

		/* older versions do not have a type */
		if (memcmp(infe.type, "infe", 4) != 0 ||
		    infe.size < 4 || infe.data[0] < 2 ||
		    !exif_heif_number(&infe, &p, (infe.data[0] == 2) ? 2 : 4, &n) ||
		    !exif_heif_number(&infe, &p, 2, &protection) ||
		    protection != 0 ||
		    !exif_range_ok(infe.size, p, 4) ||
		    memcmp(infe.data + p, "Exif", 4) != 0) continue;

		count++;
		if (exif_heif_describes(meta, n, image))
			{
			*id = n;
			return TRUE;
			}
		if (!found)
			{
			*id = n;
			found = TRUE;
			}
		}

	return found;
}

/* returns a copy of the data of an item, it can be in several pieces */
static guchar *exif_heif_item_data(ExifBox *file, ExifBox *meta, guint32 id, guint *len)
{
	ExifBox iloc;
	guint p = 4;
	guint version;
	guint offset_size, length_size, base_size, index_size;
	guint items;

	if (!exif_box_find(meta->data, meta->size, "iloc", &iloc) || iloc.size < 6) return NULL;

	version = iloc.data[0];
	if (version > 2) return NULL;

	offset_size = iloc.data[p] >> 4;
	length_size = iloc.data[p] & 0x0f;
	base_size = iloc.data[p + 1] >> 4;
	index_size = (version > 0) ? iloc.data[p + 1] & 0x0f : 0;
	p += 2;

	if (!exif_heif_number(&iloc, &p, (version < 2) ? 2 : 4, &items)) return NULL;

	while (items > 0)
		{
		ExifBox source = *file;
		GByteArray *out = NULL;
		guint item, method = 0, reference, base, pieces;

		if (!exif_heif_number(&iloc, &p, (version < 2) ? 2 : 4, &item) ||
		    (version > 0 && !exif_heif_number(&iloc, &p, 2, &method)) ||
		    !exif_heif_number(&iloc, &p, 2, &reference) ||
		    !exif_heif_number(&iloc, &p, base_size, &base) ||
		    !exif_heif_number(&iloc, &p, 2, &pieces)) return NULL;

		if (item == id)
			{
			/* only data in this file, or in the idat box */
			method &= 0x0f;
			if (reference != 0 || method > 1) return NULL;
			if (method == 1 &&
			    !exif_box_find(meta->data, meta->size, "idat", &source)) return NULL;
			out = g_byte_array_new();
			}

		while (pieces > 0)
			{
			guint index, start, length;

			if (!exif_heif_number(&iloc, &p, index_size, &index) ||
			    !exif_heif_number(&iloc, &p, offset_size, &start) ||
			    !exif_heif_number(&iloc, &p, length_size, &length)) break;

			if (out)
				{
				if (!exif_range_ok(source.size, base, start)) break;
				start += base;
				/* no length means everything up to the end */
				if (length == 0) length = source.size - start;
				if (!exif_range_ok(source.size, start, length) ||
				    out->len + length > EXIF_CONTAINER_DATA_MAX) break;
				g_byte_array_append(out, source.data + start, length);
				}
			pieces--;
			}

		if (out)
			{
			if (pieces > 0 || out->len == 0)
				{
				g_byte_array_free(out, TRUE);
				return NULL;
				}
			*len = out->len;
			return g_byte_array_free(out, FALSE);
			}
		if (pieces > 0) return NULL;

		items--;
		}

	return NULL;
}

static gint exif_heif_parse_exif(ExifData *exif, ExifBox *file, ExifBox *meta, guint32 image,
				 ExifMarker *list)
{
	guint32 id;
	guchar *data;
	guint size = 0;
	guint start;
	gint res = -1;

	if (!exif_heif_find_exif(meta, image, &id)) return FALSE;

	data = exif_heif_item_data(file, meta, id, &size);
	if (!data) return FALSE;

	/* the data begins with the distance from here to the tiff header */
	if (size > 4)
		{
		start = exif_byte_get_int32(data, EXIF_BYTE_ORDER_MOTOROLA);
		if (exif_range_ok(size - 4, start, 1))
			{
			res = exif_container_parse_exif(exif, data + 4 + start, size - 4 - start, list);
			}
		}

	g_free(data);
	return (res == 0);
}

static gint exif_heif_is_type(unsigned char *data, guint size)
{
	return (size >= 12 && memcmp(data + 4, "ftyp", 4) == 0);
}

static gint exif_heif_parse(ExifData *exif, unsigned char *data, guint size,
			    ExifMarker *list, gint parse_color)
{
	ExifHeifImage image;
	ExifBox file;
	ExifBox meta;
	guint32 id;
	gint have_exif;
	gint have_color = FALSE;

	if (!exif_heif_is_type(data, size)) return -2;

	file.type = NULL;
	file.data = data;
	file.size = size;

	if (!exif_heif_open(data, size, &meta, &id, &image)) return -1;

	have_exif = exif_heif_parse_exif(exif, &file, &meta, id, list);
	if (parse_color) have_color = exif_heif_parse_color(exif, &image);

	if (!have_exif && !have_color) return -1;

	/* These formats have their own rotation, which decoders apply. The exif
	 * orientation repeats it for information only.
	 */
	exif->upright = TRUE;
	return 0;
}


/*
 *-------------------------------------------------------------------
 * misc
 *-------------------------------------------------------------------
 */

static gint map_file(const gchar *path, void **mapping, int *size)
{
	int fd;
	struct stat fs;

	if ((fd = open(path, O_RDONLY)) == -1)
		{
		perror(path);
		return -1;
		}

	if (fstat(fd, &fs) == -1)
		{
		perror(path);
		close(fd);
		return -1;
		}

	*size = fs.st_size;

	if ((*mapping = mmap(0, *size, PROT_READ|PROT_WRITE, MAP_PRIVATE, fd, 0)) == MAP_FAILED)
		{
		perror(path);
		close(fd);
		return -1;
		}

	close(fd);
	return 0;
}

static gint unmap_file(void *mapping, int size)
{
	if (munmap(mapping, size) == -1)
		{
		perror("munmap");
		return -1;
		}

	return 0;
}

void exif_free(ExifData *exif)
{
	GList *work;

	if (!exif) return;

	work = exif->items;
	while (work)
		{
		ExifItem *item = work->data;
		work = work->next;
		exif_item_free(item);
		}

	g_list_free(exif->items);
	g_free(exif);
}

gint exif_read_hdr(const gchar *path, HdrInfo *info)
{
	ExifHeifImage image;
	ExifBox meta;
	guint32 id;
	void *f;
	int size;
	gchar *pathl;
	gint ret;
	gint hdr;

	if (!path || !info) return FALSE;

	pathl = path_from_utf8(path);
	ret = map_file(pathl, &f, &size);
	g_free(pathl);
	if (ret == -1) return FALSE;

	hdr = (exif_heif_is_type(f, size) &&
	       exif_heif_open(f, size, &meta, &id, &image) &&
	       exif_heif_hdr(&image, info));

	unmap_file(f, size);
	return hdr;
}

ExifData *exif_read(const gchar *path, gint parse_color_profile)
{
	ExifData *exif;
	void *f;
	int size, res;
	gchar *pathl;

	if (!path) return NULL;

	pathl = path_from_utf8(path);
	if (map_file(pathl, &f, &size) == -1)
		{
		g_free(pathl);
		return NULL;
		}
	g_free(pathl);

	exif = g_new0(ExifData, 1);
	exif->items = NULL;

	if ((res = exif_jpeg_parse(exif, (unsigned char *)f, size,
				   ExifKnownMarkersList,
				   parse_color_profile)) == -2 &&
	    (res = exif_webp_parse(exif, (unsigned char *)f, size,
				   ExifKnownMarkersList,
				   parse_color_profile)) == -2 &&
	    (res = exif_png_parse(exif, (unsigned char *)f, size,
				  ExifKnownMarkersList,
				  parse_color_profile)) == -2 &&
	    (res = exif_heif_parse(exif, (unsigned char *)f, size,
				   ExifKnownMarkersList,
				   parse_color_profile)) == -2)
		{
		res = exif_tiff_parse(exif, (unsigned char *)f, size, ExifKnownMarkersList);
		}

	if (res != 0)
		{
		FormatRawExifType exif_type;
		FormatRawExifParseFunc exif_parse_func;
		guint32 offset = 0;

		exif_type = format_raw_exif_offset(f, size, &offset, &exif_parse_func);
		switch (exif_type)
			{
			case FORMAT_RAW_EXIF_NONE:
			default:
				break;
			case FORMAT_RAW_EXIF_TIFF:
				res = exif_tiff_parse(exif, (unsigned char*)f + offset, size - offset,
						      ExifKnownMarkersList);
				break;
			case FORMAT_RAW_EXIF_JPEG:
				res = exif_jpeg_parse(exif, (unsigned char*)f + offset, size - offset,
						      ExifKnownMarkersList, FALSE);
				break;
			case FORMAT_RAW_EXIF_IFD_II:
			case FORMAT_RAW_EXIF_IFD_MM:
				res = exif_parse_IFD_table(exif, (unsigned char*)f, offset, size - offset,
							   (exif_type == FORMAT_RAW_EXIF_IFD_II) ?
								EXIF_BYTE_ORDER_INTEL : EXIF_BYTE_ORDER_MOTOROLA,
							   0, ExifKnownMarkersList);
				break;
			case FORMAT_RAW_EXIF_PROPRIETARY:
				if (exif_parse_func)
					{
					res = exif_parse_func((unsigned char*)f + offset, size - offset, exif);
					}
				break;
			}
		}

	if (res != 0)
		{
		exif_free(exif);
		exif = NULL;
		}

	unmap_file(f, size);

	if (exif) exif->items = g_list_reverse(exif->items);

#if 0
	exif_write_data_list(exif, stdout, TRUE);
	exif_write_data_list(exif, stdout, FALSE);
#endif

	return exif;
}

ExifItem *exif_get_item(ExifData *exif, const gchar *key)
{
	GList *work;

	if (!key) return NULL;

	work = exif->items;
	while (work)
 		{
		ExifItem *item;

		item = work->data;
		work = work->next;
		if (item->marker->key && strcmp(key, item->marker->key) == 0) return item;
                }
	return NULL;
}

#define EXIF_DATA_AS_TEXT_MAX_COUNT 16

gchar *exif_item_get_data_as_text(ExifItem *item)
{
	const ExifMarker *marker;
	gpointer data;
	GString *string;
	gchar *text;
	gint ne;
	gint i;

	if (!item) return NULL;

	marker = item->marker;
	if (!marker) return NULL;

	data = item->data;
	/* a zero element count leaves data NULL (g_malloc0(0)); return an
	 * empty string rather than dereferencing it below.
	 */
	if (!data || item->elements < 1) return g_strdup("");
	ne = item->elements;
	if (ne > EXIF_DATA_AS_TEXT_MAX_COUNT) ne = EXIF_DATA_AS_TEXT_MAX_COUNT;
	string = g_string_new("");
	switch (item->format)
		{
		case EXIF_FORMAT_UNKNOWN:
			break;
		case EXIF_FORMAT_BYTE_UNSIGNED:
		case EXIF_FORMAT_BYTE:
		case EXIF_FORMAT_UNDEFINED:
			if (ne == 1 && marker->list)
				{
				gchar *result;
				unsigned char val;

				if (item->format == EXIF_FORMAT_BYTE_UNSIGNED ||
				    item->format == EXIF_FORMAT_UNDEFINED)
					{
					val = ((unsigned char *)data)[0];
					}
				else
					{
					val = (unsigned char)(((signed char *)data)[0]);
					}

				result = exif_text_list_find_value(marker->list, (guint)val);
				string = g_string_append(string, result);
				g_free(result);
				}
			else
				{
				string = string_append_raw_bytes(string, data, ne);
				}
			break;
		case EXIF_FORMAT_STRING:
			string = g_string_append(string, (gchar *)(item->data));
			break;
		case EXIF_FORMAT_SHORT_UNSIGNED:
			if (ne == 1 && marker->list)
				{
				gchar *result;

				result = exif_text_list_find_value(marker->list, ((guint16 *)data)[0]);
				string = g_string_append(string, result);
				g_free(result);
				}
			else for (i = 0; i < ne; i++)
				{
				g_string_append_printf(string, "%s%hd", (i > 0) ? ", " : "",
							((guint16 *)data)[i]);
				}
			break;
		case EXIF_FORMAT_LONG_UNSIGNED:
			for (i = 0; i < ne; i++)
				{
				g_string_append_printf(string, "%s%ld", (i > 0) ? ", " : "",
							(unsigned long int)((guint32 *)data)[i]);
				}
			break;
		case EXIF_FORMAT_RATIONAL_UNSIGNED:
			for (i = 0; i < ne; i++)
				{
				ExifRational *r;

				r = &((ExifRational *)data)[i];
				g_string_append_printf(string, "%s%ld/%ld", (i > 0) ? ", " : "",
							(unsigned long)r->num, (unsigned long)r->den);
				}
			break;
		case EXIF_FORMAT_SHORT:
			for (i = 0; i < ne; i++)
				{
				g_string_append_printf(string, "%s%hd", (i > 0) ? ", " : "",
							((gint16 *)data)[i]);
				}
			break;
		case EXIF_FORMAT_LONG:
			for (i = 0; i < ne; i++)
				{
				g_string_append_printf(string, "%s%ld", (i > 0) ? ", " : "",
							(long int)((gint32 *)data)[i]);
				}
			break;
		case EXIF_FORMAT_RATIONAL:
			for (i = 0; i < ne; i++)
				{
				ExifRational *r;

				r = &((ExifRational *)data)[i];
				g_string_append_printf(string, "%s%ld/%ld", (i > 0) ? ", " : "",
							(long)r->num, (long)r->den);
				}
			break;
		case EXIF_FORMAT_FLOAT:
			for (i = 0; i < ne; i++)
				{
				g_string_append_printf(string, "%s%f", (i > 0) ? ", " : "",
							((float *)data)[i]);
				}
			break;
		case EXIF_FORMAT_DOUBLE:
			for (i = 0; i < ne; i++)
				{
				g_string_append_printf(string, "%s%f", (i > 0) ? ", " : "",
							((double *)data)[i]);
				}
			break;
		}

	if (item->elements > EXIF_DATA_AS_TEXT_MAX_COUNT &&
	    item->format != EXIF_FORMAT_STRING)
		{
		g_string_append(string, " ...");
		}

	text = g_string_free(string, FALSE);

	return text;
}

gint exif_item_get_integer(ExifItem *item, gint *value)
{
	if (!item) return FALSE;
	/* a count of zero (read from the file) leaves data as a zero length
	 * allocation; reading element [0] below would be out of bounds.
	 */
	if (!item->data || item->elements < 1) return FALSE;

	switch (item->format)
		{
		case EXIF_FORMAT_SHORT:
			*value = (gint)(((gint16 *)(item->data))[0]);
			return TRUE;
			break;
		case EXIF_FORMAT_SHORT_UNSIGNED:
			*value = (gint)(((guint16 *)(item->data))[0]);
			return TRUE;
			break;
		case EXIF_FORMAT_LONG:
			*value = (gint)(((gint32 *)(item->data))[0]);
			return TRUE;
			break;
		case EXIF_FORMAT_LONG_UNSIGNED:
			/* FIXME: overflow possible */
			*value = (gint)(((guint32 *)(item->data))[0]);
			return TRUE;
		default:
			/* all other type return FALSE */
			break;
		}
	return FALSE;
}

gint exif_get_integer(ExifData *exif, const gchar *key, gint *value)
{
	ExifItem *item;

	item = exif_get_item(exif, key);
	return exif_item_get_integer(item, value);
}

ExifRational *exif_item_get_rational(ExifItem *item, gint *sign)
{
	if (!item) return NULL;
	if (!item->data || item->elements < 1) return NULL;

	if (item->format == EXIF_FORMAT_RATIONAL ||
	    item->format == EXIF_FORMAT_RATIONAL_UNSIGNED)
		{
		if (sign) *sign = (item->format == EXIF_FORMAT_RATIONAL);
		return &((ExifRational *)(item->data))[0];
		}

	return NULL;
}

ExifRational *exif_get_rational(ExifData *exif, const gchar *key, gint *sign)
{
	ExifItem *item;

	item = exif_get_item(exif, key);
	return exif_item_get_rational(item, sign);
}

double exif_rational_to_double(ExifRational *r, gint sign)
{
	if (!r || r->den == 0.0) return 0.0;

	if (sign) return (double)((int)r->num) / (double)((int)r->den);
	return (double)r->num / r->den;
}

static double exif_get_rational_as_double(ExifData *exif, const gchar *key)
{
	ExifRational *r;
	gint sign;

	r = exif_get_rational(exif, key, &sign);
	return exif_rational_to_double(r, sign);
}

static GString *append_comma_text(GString *string, const gchar *text)
{
	string = g_string_append(string, ", ");
	string = g_string_append(string, text);

	return string;
}

static gchar *exif_get_formatted_by_key(ExifData *exif, const gchar *key, gint *key_valid)
{
	/* must begin with f, else not formatted */
	if (key[0] != 'f')
		{
		if (key_valid) *key_valid = FALSE;
		return NULL;
		}

	if (key_valid) *key_valid = TRUE;

	if (strcmp(key, "fCamera") == 0)
		{
		gchar *text;
		gchar *make = exif_get_data_as_text(exif, "Make");
		gchar *model = exif_get_data_as_text(exif, "Model");
		gchar *software = exif_get_data_as_text(exif, "Software");

		text = g_strdup_printf("%s%s%s%s%s%s", (make) ? make : "", ((make) && (model)) ? " " : "",
						       (model) ? model : "",
						       (software) ? " (" : "",
						       (software) ? software : "",
						       (software) ? ")" : "");

		g_free(make);
		g_free(model);
		g_free(software);
		return text;
		}
	if (strcmp(key, "fDateTime") == 0)
		{
		gchar *text = exif_get_data_as_text(exif, "DateTimeOriginal");
		gchar *subsec = NULL;
		if (text) subsec = exif_get_data_as_text(exif, "SubsecTimeOriginal");
		if (!text)
			{
			text = exif_get_data_as_text(exif, "DateTime");
			if (text) subsec = exif_get_data_as_text(exif, "SubsecTime");
			}
		if (subsec)
			{
			gchar *tmp = text;
			text = g_strconcat(tmp, ".", subsec, NULL);
			g_free(tmp);
			g_free(subsec);
			}
		return text;
		}
	if (strcmp(key, "fShutterSpeed") == 0)
		{
		ExifRational *r;

		r = exif_get_rational(exif, "ExposureTime", NULL);
		if (r && r->num && r->den)
			{
			double n = (double)r->den / (double)r->num;
			return g_strdup_printf("%s%.0fs", n > 1.0 ? "1/" : "",
							  n > 1.0 ? n : 1.0 / n);
			}
		r = exif_get_rational(exif, "ShutterSpeedValue", NULL);
		if (r && r->num  && r->den)
			{
			double n = pow(2.0, exif_rational_to_double(r, TRUE));

			/* Correct exposure time to avoid values like 1/91s (seen on Minolta DImage 7) */
			if (n > 1.0 && (int)n - ((int)(n/10))*10 == 1) n--;

			return g_strdup_printf("%s%.0fs", n > 1.0 ? "1/" : "",
							  n > 1.0 ? floor(n) : 1.0 / n);	
			}
		return NULL;
		}
	if (strcmp(key, "fAperture") == 0)
		{
		double n;

		n = exif_get_rational_as_double(exif, "FNumber");
		if (n == 0.0) n = exif_get_rational_as_double(exif, "ApertureValue");
		if (n == 0.0) return NULL;

		return g_strdup_printf("f/%.1f", n);
		}
	if (strcmp(key, "fExposureBias") == 0)
		{
		ExifRational *r;
		gint sign;
		double n;

		r = exif_get_rational(exif, "ExposureBiasValue", &sign);
		if (!r) return NULL;

		n = exif_rational_to_double(r, sign);
		return g_strdup_printf("%+.1f", n);
		}
	if (strcmp(key, "fFocalLength") == 0)
		{
		double n;

		n = exif_get_rational_as_double(exif, "FocalLength");
		if (n == 0.0) return NULL;
		return g_strdup_printf("%.2f mm", n);
		}
	if (strcmp(key, "fISOSpeedRating") == 0)
		{
		gchar *text;

		text = exif_get_data_as_text(exif, "ISOSpeedRatings");
		/* kodak may set this instead */
		if (!text) text = exif_get_data_as_text(exif, "ExposureIndex");
		return text;
		}
	if (strcmp(key, "fSubjectDistance") == 0)
		{
		ExifRational *r;
		gint sign;
		double n;

		r = exif_get_rational(exif, "SubjectDistance", &sign);
		if (!r) return NULL;

		if ((long)r->num == 0xffffffff) return g_strdup(_("infinity"));
		if ((long)r->num == 0) return g_strdup(_("unknown"));

		n = exif_rational_to_double(r, sign);
		/* every other branch returns heap memory that the caller frees,
		 * so this must g_strdup too; returning the static _("unknown")
		 * pointer led to an invalid free() in the caller.
		 */
		if (n == 0.0) return g_strdup(_("unknown"));
		return g_strdup_printf("%.3f m", n);
		}
	if (strcmp(key, "fFlash") == 0)
		{
		/* grr, flash is a bitmask... */
		GString *string;
		gchar *text;
		gint n;
		gint v;

		if (!exif_get_integer(exif, "Flash", &n)) return NULL;

		/* Exif 2.1 only defines first 3 bits */
		if (n <= 0x07) return exif_text_list_find_value(ExifFlashList, n);

		/* must be Exif 2.2 */
		string = g_string_new("");

		/* flash fired (bit 0) */
		string = g_string_append(string, (n & 0x01) ? _("yes") : _("no"));

		/* flash mode (bits 3, 4) */
		v = (n >> 3) & 0x03;
		if (v) string = append_comma_text(string, _("mode:"));
		switch (v)
			{
			case 1:
				string = g_string_append(string, _("on"));
				break;
			case 2:
				string = g_string_append(string, _("off"));
				break;
			case 3:
				string = g_string_append(string, _("auto"));
				break;
			}

		/* return light (bits 1, 2) */
		v = (n >> 1) & 0x03;
		if (v == 2) string = append_comma_text(string, _("not detected by strobe"));
		if (v == 3) string = append_comma_text(string, _("detected by strobe"));

		/* we ignore flash function (bit 5) */

		/* red-eye (bit 6) */
		if ((n >> 5) & 0x01) string = append_comma_text(string, _("red-eye reduction"));

		text = g_string_free(string, FALSE);
		return text;
		}
	if (strcmp(key, "fResolution") == 0)
		{
		ExifRational *rx, *ry;
		gchar *units;
		gchar *text;

		rx = exif_get_rational(exif, "XResolution", NULL);
		ry = exif_get_rational(exif, "YResolution", NULL);
		if (!rx || !ry) return NULL;

		units = exif_get_data_as_text(exif, "ResolutionUnit");
		text = g_strdup_printf("%0.f x %0.f (%s/%s)", rx->den ? (double)rx->num / rx->den : 1.0,
							      ry->den ? (double)ry->num / ry->den : 1.0,
							      _("dot"), (units) ? units : _("unknown"));

		g_free(units);
		return text;
		}

	if (key_valid) *key_valid = FALSE;
	return NULL;
}

gchar *exif_get_data_as_text(ExifData *exif, const gchar *key)
{
	ExifItem *item;
	gchar *text;
	gint key_valid;

	if (!key) return NULL;

	text = exif_get_formatted_by_key(exif, key, &key_valid);
	if (key_valid) return text;

	item = exif_get_item(exif, key);
	if (item) return exif_item_get_data_as_text(item);

	return NULL;
}

const gchar *exif_get_description_by_key(const gchar *key)
{
	gint i;

	if (!key) return NULL;

	i = 0;
	while (ExifFormattedList[i].key != NULL)
		{
		if (strcmp(key, ExifFormattedList[i].key) == 0) return _(ExifFormattedList[i].description);
		i++;
		}

	i = 0;
	while (ExifKnownMarkersList[i].tag > 0)
		{
		if (strcmp(key, ExifKnownMarkersList[i].key) == 0) return _(ExifKnownMarkersList[i].description);
		i++;
		}

	return NULL;
}

static void exif_write_item(FILE *f, ExifItem *item)
{
	gchar *text;

	text = exif_item_get_data_as_text(item);
	if (text)
		{
		fprintf(f, "%4x %9s %30s %s\n", item->tag, ExifFormatList[item->format].short_name,
			exif_item_get_tag_name(item), text);
		}
	g_free(text);
}

void exif_write_data_list(ExifData *exif, FILE *f, gint human_readable_list)
{
	if (!f || !exif) return;

	fprintf(f, " tag   format                             key value\n");
	fprintf(f, "----------------------------------------------------\n");

	if (human_readable_list)
		{
		gint i;

		i = 0;
		while (ExifFormattedList[i].key)
			{
			gchar *text;

			text = exif_get_formatted_by_key(exif, ExifFormattedList[i].key, NULL);
			if (text)
				{
				fprintf(f, "     %9s %30s %s\n", "string", ExifFormattedList[i].key, text);
				}
			i++;
			}
		}
	else
		{
		GList *work;

		work = exif->items;
		while (work)
			{
			ExifItem *item;

			item = work->data;
			work = work->next;

			exif_write_item(f, item);
			}
		}
	fprintf(f, "----------------------------------------------------\n");
}


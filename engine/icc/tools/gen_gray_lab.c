#include <stdio.h>
#include <math.h>
#include "lcms2mt.h"

static double srgb_eotf(double x)
{
	return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
}

static int set_text(cmsContext ctx, cmsHPROFILE p, cmsTagSignature sig, const char *text)
{
	cmsMLU *mlu = cmsMLUalloc(ctx, 1);
	int ok = cmsMLUsetASCII(ctx, mlu, "en", "US", text);
	ok = ok && cmsWriteTag(ctx, p, sig, mlu);
	cmsMLUfree(ctx, mlu);
	return ok;
}

int main(int argc, char **argv)
{
	cmsContext ctx = NULL;
	cmsUInt16Number table[1024];
	int i;
	const char *copyright = "No copyright, use freely";

	for (i = 0; i < 1024; i++)
		table[i] = (cmsUInt16Number)floor(srgb_eotf(i / 1023.0) * 65535.0 + 0.5);
	cmsToneCurve *trc = cmsBuildTabulatedToneCurve16(ctx, 1024, table);
	cmsCIExyY d50 = *cmsD50_xyY(ctx);
	cmsHPROFILE gray = cmsCreateGrayProfile(ctx, &d50, trc);
	cmsSetProfileVersion(ctx, gray, 2.1);
	set_text(ctx, gray, cmsSigProfileDescriptionTag, "Montecristo Gray");
	set_text(ctx, gray, cmsSigCopyrightTag, copyright);
	if (!cmsSaveProfileToFile(ctx, gray, "gray.icc")) return 1;

	cmsHPROFILE lab = cmsCreateLab2Profile(ctx, NULL);
	cmsSetDeviceClass(ctx, lab, cmsSigColorSpaceClass);
	cmsSetProfileVersion(ctx, lab, 2.1);
	set_text(ctx, lab, cmsSigProfileDescriptionTag, "Montecristo Lab");
	set_text(ctx, lab, cmsSigCopyrightTag, copyright);
	if (argc > 1) {

		cmsPipeline *pl = (cmsPipeline *)cmsReadTag(ctx, lab, cmsSigAToB0Tag);
		if (pl) cmsWriteTag(ctx, lab, cmsSigBToA0Tag, pl);
	}
	if (!cmsSaveProfileToFile(ctx, lab, "lab.icc")) return 2;
	return 0;
}

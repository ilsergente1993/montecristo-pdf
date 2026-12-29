#include <stdio.h>
#include <math.h>
#include "lcms2mt.h"

static cmsContext ctx = NULL;

static const cmsCIExyY d65 = {0.3127, 0.3290, 1.0};
static const cmsCIExyYTRIPLE prim = {
	{0.6400, 0.3300, 1.0}, {0.2100, 0.7100, 1.0}, {0.1500, 0.0600, 1.0}};

static double M[3][3], Mi[3][3];
static double Wp[3];

static cmsStage *id_curves(int n)
{
	static const cmsUInt16Number t[2] = {0, 65535};
	cmsToneCurve *c[4];
	int i;
	for (i = 0; i < n; i++) c[i] = cmsBuildTabulatedToneCurve16(ctx, 2, t);
	return cmsStageAllocToneCurves(ctx, n, c);
}

static void on_error(cmsContext c, cmsUInt32Number code, const char *text)
{
	fprintf(stderr, "lcms: %s\n", text);
}

static int set_text(cmsTagSignature sig, cmsHPROFILE p, const char *text)
{
	cmsMLU *mlu = cmsMLUalloc(ctx, 1);
	int ok = cmsMLUsetASCII(ctx, mlu, "en", "US", text);
	ok = ok && cmsWriteTag(ctx, p, sig, mlu);
	cmsMLUfree(ctx, mlu);
	return ok;
}

static void inv3(double m[3][3], double o[3][3])
{
	double a = m[0][0], b = m[0][1], c = m[0][2], d = m[1][0], e = m[1][1], f = m[1][2],
	       g = m[2][0], h = m[2][1], i = m[2][2];
	double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
	o[0][0] = (e * i - f * h) / det; o[0][1] = (c * h - b * i) / det; o[0][2] = (b * f - c * e) / det;
	o[1][0] = (f * g - d * i) / det; o[1][1] = (a * i - c * g) / det; o[1][2] = (c * d - a * f) / det;
	o[2][0] = (d * h - e * g) / det; o[2][1] = (b * g - a * h) / det; o[2][2] = (a * e - b * d) / det;
}

static cmsUInt16Number enc16(double v)
{

	double x = v * 32768.0;
	if (x < 0) x = 0;
	if (x > 65535) x = 65535;
	return (cmsUInt16Number)floor(x + 0.5);
}

static cmsUInt16Number unit16(double v)
{
	if (v < 0) v = 0;
	if (v > 1) v = 1;
	return (cmsUInt16Number)floor(v * 65535.0 + 0.5);
}

static cmsInt32Number a2b_sampler(cmsContext c, const cmsUInt16Number in[], cmsUInt16Number out[], void *cargo)
{
	double cmyk[4], rgb[3];
	int i, j;
	for (i = 0; i < 4; i++) cmyk[i] = in[i] / 65535.0;
	for (i = 0; i < 3; i++) rgb[i] = 1.0 - fmin(1.0, cmyk[i] + cmyk[3]);
	for (i = 0; i < 3; i++) {
		double s = 0;
		for (j = 0; j < 3; j++) s += M[i][j] * rgb[j];
		out[i] = enc16(s);
	}
	return 1;
}

static cmsInt32Number b2a_sampler(cmsContext c, const cmsUInt16Number in[], cmsUInt16Number out[], void *cargo)
{
	double xyz[3], rgb[3];
	int i, j;
	for (i = 0; i < 3; i++) xyz[i] = in[i] / 65535.0 * Wp[i];
	for (i = 0; i < 3; i++) {
		double s = 0;
		for (j = 0; j < 3; j++) s += Mi[i][j] * xyz[j];
		rgb[i] = fmin(1.0, fmax(0.0, s));
	}
	out[0] = unit16(1.0 - rgb[0]);
	out[1] = unit16(1.0 - rgb[1]);
	out[2] = unit16(1.0 - rgb[2]);
	out[3] = 0;
	return 1;
}

int main(void)
{
	const char *copyright = "No copyright, use freely";
	cmsCIExyY d50 = *cmsD50_xyY(ctx);
	const cmsCIEXYZ *wp50 = cmsD50_XYZ(ctx);
	cmsToneCurve *lin = cmsBuildGamma(ctx, 1.0);
	cmsToneCurve *lin3[3] = {lin, lin, lin};
	cmsHPROFILE p;

	cmsSetLogErrorHandler(ctx, on_error);

	p = cmsCreateGrayProfile(ctx, &d50, lin);
	cmsSetProfileVersion(ctx, p, 2.1);
	set_text(cmsSigProfileDescriptionTag, p, "Montecristo PS Gray");
	set_text(cmsSigCopyrightTag, p, copyright);
	cmsWriteTag(ctx, p, cmsSigMediaBlackPointTag, &black0);
	if (!cmsSaveProfileToFile(ctx, p, "ps_gray.icc")) return 1;
	cmsCloseProfile(ctx, p);

	p = cmsCreateRGBProfile(ctx, &d65, &prim, lin3);
	cmsSetProfileVersion(ctx, p, 2.1);
	set_text(cmsSigProfileDescriptionTag, p, "Montecristo PS RGB");
	set_text(cmsSigCopyrightTag, p, copyright);
	cmsWriteTag(ctx, p, cmsSigMediaBlackPointTag, &black0);
	if (!cmsSaveProfileToFile(ctx, p, "ps_rgb.icc")) return 2;

	{
		cmsCIEXYZ *r = cmsReadTag(ctx, p, cmsSigRedColorantTag);
		cmsCIEXYZ *g = cmsReadTag(ctx, p, cmsSigGreenColorantTag);
		cmsCIEXYZ *b = cmsReadTag(ctx, p, cmsSigBlueColorantTag);
		M[0][0] = r->X; M[1][0] = r->Y; M[2][0] = r->Z;
		M[0][1] = g->X; M[1][1] = g->Y; M[2][1] = g->Z;
		M[0][2] = b->X; M[1][2] = b->Y; M[2][2] = b->Z;
		inv3(M, Mi);
		Wp[0] = wp50->X; Wp[1] = wp50->Y; Wp[2] = wp50->Z;
	}
	cmsCloseProfile(ctx, p);

	p = cmsCreateProfilePlaceholder(ctx);
	cmsSetProfileVersion(ctx, p, 2.1);
	cmsSetDeviceClass(ctx, p, cmsSigOutputClass);
	cmsSetColorSpace(ctx, p, cmsSigCmykData);
	cmsSetPCS(ctx, p, cmsSigXYZData);
	set_text(cmsSigProfileDescriptionTag, p, "Montecristo PS CMYK");
	set_text(cmsSigCopyrightTag, p, copyright);
	cmsWriteTag(ctx, p, cmsSigMediaWhitePointTag, wp50);
	cmsWriteTag(ctx, p, cmsSigMediaBlackPointTag, &black0);
	{
		cmsPipeline *pl = cmsPipelineAlloc(ctx, 4, 3);
		cmsStage *clut = cmsStageAllocCLut16bit(ctx, 5, 4, 3, NULL);
		cmsStageSampleCLut16bit(ctx, clut, a2b_sampler, NULL, 0);
		cmsPipelineInsertStage(ctx, pl, cmsAT_END, id_curves(4));
		cmsPipelineInsertStage(ctx, pl, cmsAT_END, clut);
		cmsPipelineInsertStage(ctx, pl, cmsAT_END, id_curves(3));
		if (!cmsWriteTag(ctx, p, cmsSigAToB0Tag, pl)) return 3;
		cmsPipelineFree(ctx, pl);
	}
	{

		double mat[9] = {2.0 / Wp[0], 0, 0, 0, 2.0 / Wp[1], 0, 0, 0, 2.0 / Wp[2]};
		cmsPipeline *pl = cmsPipelineAlloc(ctx, 3, 4);
		cmsStage *clut = cmsStageAllocCLut16bit(ctx, 5, 3, 4, NULL);
		cmsStageSampleCLut16bit(ctx, clut, b2a_sampler, NULL, 0);
		cmsPipelineInsertStage(ctx, pl, cmsAT_END, cmsStageAllocMatrix(ctx, 3, 3, mat, NULL));
		cmsPipelineInsertStage(ctx, pl, cmsAT_END, id_curves(3));
		cmsPipelineInsertStage(ctx, pl, cmsAT_END, clut);
		cmsPipelineInsertStage(ctx, pl, cmsAT_END, id_curves(4));
		if (!cmsWriteTag(ctx, p, cmsSigBToA0Tag, pl)) return 4;
		cmsPipelineFree(ctx, pl);
	}
	if (!cmsSaveProfileToFile(ctx, p, "ps_cmyk.icc")) return 5;
	return 0;
}

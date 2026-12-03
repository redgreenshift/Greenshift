#include "Project Greenshift.h"
/*
 *  Copyright (C) 2001-2026 Jared Ivey
 *
 *  This file is part of Project Greenshift
 *
 *  OSI Certified Open Source Software
 *
 *  Project Greenshift is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation; version 2 only.
 *
 *  Project Greenshift is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with this program; if not, write to the Free Software Foundation, Inc.,
 *  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

 /****************************************************************************
  *
  * BitCanvas
  *
  ****************************************************************************/

//ESP reference instructions are larger than EBP references.

#include "BitCanvas.h"

#include "ColorUtils.hpp"
#include "ContiguousAlignedMemory.hpp"
#include "CpuFeatures.hpp"
#include "DeltaField.h"
#include "DeltaTween.h"
#include "MyDictionary.h"
#include "Expression.h"
#include "MathUtils.hpp"
#include "Palette.h"
#include "TweenThread.h"

#include <cstdint>
#include <cstdlib>
#include <emmintrin.h> // SSE2 intrinsics
#include <immintrin.h> // AVX/AVX2/AVX-512 intrinsics
//#include <mm3dnow.h>
//#include <emmintrin.h>
//#include <xmmintrin.h>
#ifdef USE_MMX_INTRINSICS
#include <mmintrin.h> // MMX intrinsics
#endif
#include <smmintrin.h> // SSE4.1 intrinsics
#include <tmmintrin.h> // SSSE3 intrinsics
#include <string.h>
//#include <dvec.h>
//#include <fvec.h>
//#include <ivec.h>

//#include <Regstr.h>
//#include <Sqlole.h>
//#include <Wininet.h>

//#include <complex>
//_INFCODE
//_NANCODE

__forceinline __m128i Exp5a_SSE41_PackedDomainMathKernel64(__m128i srcPixel12, __m128i srcPixel34);
__forceinline __m128i Exp5b_SSE2_MathKernel64(__m128i srcPixel12, __m128i srcPixel34);
__forceinline __m128i Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Mask(__m128i srcPixel12, __m128i srcPixel34);
__forceinline __m128i Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Shift(__m128i srcPixel12, __m128i srcPixel34);
static __forceinline __m128i mullo_epi32_emulated_sse2(__m128i a, __m128i b);
__forceinline __m256i combine_sse_to_avx(__m128i resultA, __m128i resultB);
__forceinline __m128i Exp7d_AVX2_AdaptedPackedDomainMathKernel128_Mask(__m256i srcPixel12, __m256i srcPixel34);
__forceinline __m128i Exp7d_AVX2_AdaptedPackedDomainMathKernel128_Shift(__m256i srcPixel12, __m256i srcPixel34);
__forceinline __m256i Exp8a_AVX2_TraditionalMathKernel256(const __m256i a, const __m256i b, const __m256i c, const __m256i d);
__forceinline __m256i Exp8c_AVX2_TraditionalMathKernel256(const __m256i a, const __m256i b, const __m256i c, const __m256i d);
__forceinline __m512i Exp10a_AVX512_TraditionalMathKernel512(const __m512i a, const __m512i b, const __m512i c, const __m512i d);
__forceinline __m256i Exp11a_AVX512_AdaptedPackedDomainMathKernel256_Mask(__m512i srcPixel12, __m512i srcPixel34);
__forceinline __m256i Exp11a_AVX512_AdaptedPackedDomainMathKernel256_Shift(__m512i srcPixel12, __m512i srcPixel34);
__forceinline __m512i simulate_avx512_hadd_epi16(__m512i a);


/*
 * extra size should be multiple of DWORD so generic copy last line
 * can use 32 bit memory access to move the data for all bit depths.
 */

 /*
  * error checking is lacking.
  *
  * PREFETCH1() prefetches memory to the cache

 16-byte alignment is required for most SSE instructions. If VectorC incorrectly assumes 16-byte alignment, you will get alignment exceptions. Also, unaligned memory accesses are significantly slower than aligned accesses
  */



  /*
   * Use CreateDibSection to create a bitmap whose pixels are directly addressable
   * from a program but which also has an HBITMAP handle for GDI use.
   */


   /*
	* HACK to get OpenGL to work
	*/
void* BitCanvas::GetPixelMemory(dword_t* nWidth, dword_t* nHeight, dword_t* nPixelFormat)
{

	*nWidth = BufferWidth();
	*nHeight = BufferHeight();
	*nPixelFormat = BitDepth() / BITS_PER_BYTE;

	return m_pWriteOnlyBuffer;
}


/****************************************************************************
 *
 * New - creates a new BitCanvas with the specified arguments
 *
 * pre: *outBitCanvas is not NULL
 *
 ****************************************************************************/
error_t    BitCanvas::New( //const dword_t dwWidth,
	//const dword_t dwHeight,
	//const dword_t dwBitDepth,
	BitCanvas** outBitCanvas,
	MyDictionary<mychar_t*>* inConfig,
	MyDictionary<EXPRESSIONDESCRIPTION*>* inGlobals,
	MyDictionary<value_t*>* inValues)
{
	error_t  err = SUCCESS;
	dword_t  dwWidth;
	dword_t  dwHeight;
	dword_t  dwBitDepth;
	dword_t  dwByteDepth;
	dword_t  dwLCM;
	dword_t  dwDWORDPitch;
	PIXELMAPDESCRIPTION pmd{};
	TWEENDESCRIPTION    tween_description{};
	value_t nWidth, nHeight, nBitDepth;
	value_t* pValue;

	if (outBitCanvas == NULL || inConfig == NULL)
		return ERR_NULL;

	if (inValues != NULL)
	{
		inValues->SetValue("canvas_width", &nWidth);
		inValues->SetValue("canvas_height", &nHeight);
		inValues->SetValue("canvas_depth", &nBitDepth);
	}

	nWidth = 640;
	nHeight = 380;
	nBitDepth = 8;

	//    dwWidth    = LCLIP( atol( inConfig->GetValue( "visible_width",  "640" )) );
	//    dwHeight   = LCLIP( atol( inConfig->GetValue( "visible_height", "360" )) );
	//    dwBitDepth = LCLIP( atol( inConfig->GetValue( "calculated_depth", "8" )) );

	dwBitDepth = (dword_t)Expression::Evaluate(inConfig->GetValue("canvas_depth"), nBitDepth, inValues, inGlobals);
	nBitDepth = (value_t)dwBitDepth;

	dwWidth = (dword_t)Expression::Evaluate(inConfig->GetValue("canvas_width"), nWidth, inValues, inGlobals);
	nWidth = (value_t)dwWidth;
	if (inValues != NULL)
	{
		pValue = inValues->GetValue("buffer_width", &nWidth);
		if (*pValue < nWidth)
		{
			dwWidth = (dword_t)*pValue;
			nWidth = (value_t)dwWidth;
		}
	}

	dwHeight = (dword_t)Expression::Evaluate(inConfig->GetValue("canvas_height"), nHeight, inValues, inGlobals);
	dwHeight -= dwHeight % 2; /* make the height even */
	nHeight = (value_t)dwHeight;
	if (inValues != NULL)
	{
		pValue = inValues->GetValue("buffer_height", &nHeight);
		if (*pValue < nHeight)
		{
			dwHeight = (dword_t)*pValue;
			dwHeight -= dwHeight % 2; /* make the height even */
			nHeight = (value_t)dwHeight;
		}
	}


	if (inValues != NULL)
	{
		inValues->RemoveValue("canvas_depth");
		inValues->RemoveValue("canvas_height");
		inValues->RemoveValue("canvas_width");
	}

	if (dwBitDepth == 24)
		dwBitDepth = 32;

	if (dwBitDepth <= 8)
	{
		dwBitDepth = 8;
		dwByteDepth = 1;
		dwLCM = 4;
	}
	else
		if (dwBitDepth <= 16)
		{
			dwBitDepth = 16;
			dwByteDepth = 2;
			dwLCM = 2;
		}
		else
		{
			dwBitDepth = 32;
			dwByteDepth = 4;
			dwLCM = 1;
		}


	dwWidth = dwWidth - (dwWidth % dwLCM);

	dwDWORDPitch = dwWidth * dwByteDepth / sizeof(dword_t);


	/*
	 * visible_width * byte_depth MUST be a multiple of 4
	 */

	tween_description.dwFrameSize = dwWidth * dwHeight * sizeof(PIXELMAP);
	pmd.dwWidth = dwWidth;
	pmd.dwHeight = dwHeight;

	tween_description.dwMaximumFrames
		= LCLIP(atol(inConfig->GetValue("maximum_frames", "16")));

	tween_description.dwDefaultFrames
		= LCLIP(atol(inConfig->GetValue("default_frames", "8")));

	tween_description.dwDefaultFrames
		= min(tween_description.dwDefaultFrames,
			tween_description.dwMaximumFrames);

	tween_description.dwTweenFrameRepeatValue
		= atol(inConfig->GetValue("tween_repeat", "4"));

	tween_description.dwPlainFrameRepeatValue
		= atol(inConfig->GetValue("plain_repeat", "1"));

	tween_description.pData = &pmd;

	/*
	 * create the BitCanvas based on the requested bit depth
	 */
	switch (dwBitDepth)
	{
	case 8:
		*outBitCanvas = new BitCanvas8(dwWidth, dwHeight, tween_description);
		break;

	case 16:
		*outBitCanvas = new BitCanvas16(dwWidth, dwHeight, tween_description);
		break;

	case 24:
	case 32:
		*outBitCanvas = new BitCanvas32(dwWidth, dwHeight, tween_description);
		break;

	default: /* error: invalid bit depth */
		*outBitCanvas = NULL;
	}

	if (*outBitCanvas == NULL)
		return ERR_BITCANVAS;


	/*
	 * initialize the BitCanvas
	 */
	if ((err = (*outBitCanvas)->Initialize()) == SUCCESS)
		return SUCCESS;
	else
	{
		delete* outBitCanvas;
		return err;
	}

}




/****************************************************************************
 *
 * BitCanvas - constructor
	 *
	 * ok, I admit that m_dwCacheLength equation needs some explaining
	 *
	 * since the variable is a constant, I have to put everything on one line
	 * but I'll break it down in this comment so it's easier to understand
	 *
	 * I want to set the number of dwords to cache
	 *
	 * first the number of pixels I want to cache is
	 *    pixels_to_cache   =  width + 1
	 *
	 * simple right?  That's just the first line plus one more pixel
	 *
	 * next it might be nice to know how many bytes are required for a pixel
	 *  bytes_per_pixel   = bits_per_pixel / bits_per_byte
	 *
	 * next I need to know how many bytes that will be
	 *  bytes_to_cache    = pixels_to_cache * bytes_per_pixel
	 *
	 * Now that I know how many bytes I want to cache, all that's left
	 * is to determine the number of DWORDs necessary to store those bytes
	 *  dwords_to_cache   = (bytes_to_cache - 1) / bytes_per_dword + 1
	 *
 ****************************************************************************/
BitCanvas::BitCanvas(const dword_t dwWidth,
	const dword_t dwHeight,
	const dword_t dwBitDepth,
	const TWEENDESCRIPTION& tween_description) :
	m_dwBitDepth(dwBitDepth),
	m_dwBufferWidth(dwWidth),
	m_dwBufferHeight(dwHeight),
	m_dwHalfWidth(dwWidth >> 1),
	m_dwHalfHeight(dwHeight >> 1),
	m_hTransitionTable(tween_description),
	m_dwBufferByteLength(dwWidth* dwHeight* dwBitDepth / BITS_PER_BYTE),
	m_dwBufferLength(dwWidth* dwHeight),
	m_dwCacheLength(((dwWidth + 1) * dwBitDepth / BITS_PER_BYTE - 1) / sizeof(dword_t) + 1),
	m_nLineWidthFactor(dwWidth / 640.0f)
{
	/*
	 * initialize all members
	 */
	m_pDelta = NULL;

	m_pReadOnlyBuffer = NULL; /* aligned buffer */
	m_pWriteOnlyBuffer = NULL; /* aligned buffer */

	//    m_pPaletteEntry           = PGetPalette()->palPalEntry; /* so I don't have to keep dereferencing */

		/*
		 * MMX is only *actually* used for 32 bit color.
		 * OUTDATED: So, the fastest C++ only routines for 8 and 16 are "x86"
		 *
		 * UPDATE:
		 * I'm exploring SSE2 implementations for 8 and 16bit, as SSE has superseded MMX.
		 * 32bit color originally defaulted to "CPP" but can optionally use "MMX" if detected.
		 * All the other versions have varying levels of optimized code.
		 */
	if (SupportsAVX512())
		m_nDeltaOptimizationLevel = OL_AVX512BW;
	else if (SupportsAVX2())
		m_nDeltaOptimizationLevel = OL_AVX2;
	else if (SupportsSSE41())
		m_nDeltaOptimizationLevel = OL_SSE41;
	else if (SupportsSSSE3())
		m_nDeltaOptimizationLevel = OL_SSSE3;
	else if (SupportsSSE2())
		m_nDeltaOptimizationLevel = OL_SSE2;
	else if (SupportsMMX())
		m_nDeltaOptimizationLevel = OL_MMX;
	else
		m_nDeltaOptimizationLevel = OL_x86; // OL_CPP is unoptimized, but OL_x86 and OL_CPP only use instructions available on x86


	SetDrawingAspect(0.0f, false);

	m_visibleX.SetBounds(0.0f, (value_t)(BufferWidth() - 1));
	m_visibleY.SetBounds(0.0f, (value_t)(BufferHeight() - 1));
	//m_visibleX.SetInterval( 0, min(m_pBitCanvas->BufferWidth(), m_pBitCanvas->BufferHeight()) );
	//m_visibleY.SetInterval( 0, min(m_pBitCanvas->BufferWidth(), m_pBitCanvas->BufferHeight()) );

		/*
		 * why is this right again?  I need to verify its correctness.
		 *
		 * It's wrong, it should be based on SCREEN dimensions and aspect
		 */
	m_logicalX.SetBounds(-(value_t)BufferWidth() * 1.0f / (value_t)min(BufferWidth(), BufferHeight()),
		(value_t)BufferWidth() * 1.0f / (value_t)min(BufferWidth(), BufferHeight()));
	m_logicalY.SetBounds(-(value_t)BufferHeight() * 1.0f / (value_t)min(BufferWidth(), BufferHeight()),
		(value_t)BufferHeight() * 1.0f / (value_t)min(BufferWidth(), BufferHeight()));


#ifdef USE_BITMAP
	m_hDC = NULL;

	/*
	biHeight
	Specifies the height of the bitmap, in pixels. If biHeight is positive,
	the bitmap is a bottom-up DIB and its origin is the lower-left corner.
	If biHeight is negative, the bitmap is a top-down DIB and its origin is
	the upper-left corner.

	If biHeight is negative, indicating a top-down DIB, biCompression must
	be either BI_RGB or BI_BITFIELDS. Top-down DIBs cannot be compressed.

	Windows 98, Windows 2000: If biCompression is BI_JPEG or BI_PNG, the
	biHeight member specifies the height of the decompressed JPEG or PNG
	image file, respectively.


	 */


#ifdef USE_DOUBLE_BITMAP
	m_hDoubleBitmap = NULL;

	ZeroMemory(&m_hDoubleBitmapInfo, sizeof(m_hDoubleBitmapInfo));
	m_hDoubleBitmapInfo.bmiHeader.biSize = sizeof(m_hDoubleBitmapInfo.bmiHeader);
	m_hDoubleBitmapInfo.bmiHeader.biWidth = BufferWidth();
#ifdef INVERTED_BITMAP
	m_hDoubleBitmapInfo.bmiHeader.biHeight = ((long)BufferHeight() + 2) * 2;
#else
	m_hDoubleBitmapInfo.bmiHeader.biHeight = -((long)BufferHeight() + 2) * 2;
#endif
	m_hDoubleBitmapInfo.bmiHeader.biPlanes = 1;
	m_hDoubleBitmapInfo.bmiHeader.biBitCount = (WORD)BitDepth();
	m_hDoubleBitmapInfo.bmiHeader.biCompression = BI_RGB;
	//    m_hDoubleBitmapInfo.bmiHeader.biCompression   = BI_BITFIELDS;
	m_hDoubleBitmapInfo.bmiHeader.biSizeImage = 0;
	m_hDoubleBitmapInfo.bmiHeader.biXPelsPerMeter = 0;
	m_hDoubleBitmapInfo.bmiHeader.biYPelsPerMeter = 0;
	m_hDoubleBitmapInfo.bmiHeader.biClrUsed = 0;
	m_hDoubleBitmapInfo.bmiHeader.biClrImportant = 0;


	/*
		if( BitDepth() == 16 )
		{
			((DWORD*)m_hDoubleBitmapInfo.bmiColors)[0] = 0x0000F800;
			((DWORD*)m_hDoubleBitmapInfo.bmiColors)[1] = 0x000007E0;
			((DWORD*)m_hDoubleBitmapInfo.bmiColors)[2] = 0x0000001F;
		}
		else
		if( BitDepth() == 32 )
		{
			((DWORD*)m_hDoubleBitmapInfo.bmiColors)[0] = 0x00FF0000;
			((DWORD*)m_hDoubleBitmapInfo.bmiColors)[1] = 0x0000FF00;
			((DWORD*)m_hDoubleBitmapInfo.bmiColors)[2] = 0x000000FF;
		}/**/

#else // not Double Bitmap

	m_hReadOnlyBitmap = NULL;
	m_hWriteOnlyBitmap = NULL;


	ZeroMemory(&m_hReadOnlyBitmapInfo, sizeof(m_hReadOnlyBitmapInfo));
	m_hReadOnlyBitmapInfo.bmiHeader.biSize = sizeof(m_hReadOnlyBitmapInfo.bmiHeader);
	m_hReadOnlyBitmapInfo.bmiHeader.biWidth = BufferWidth();
#ifdef TOP_DOWN_DIB
	m_hReadOnlyBitmapInfo.bmiHeader.biHeight = ((long)BufferHeight() + 2);
#else
	m_hReadOnlyBitmapInfo.bmiHeader.biHeight = -((long)BufferHeight() + 2);
#endif
	m_hReadOnlyBitmapInfo.bmiHeader.biPlanes = 1;
	m_hReadOnlyBitmapInfo.bmiHeader.biBitCount = (WORD)BitDepth();
	m_hReadOnlyBitmapInfo.bmiHeader.biCompression = BI_RGB;
	//    m_hReadOnlyBitmapInfo.bmiHeader.biCompression   = BI_BITFIELDS;
	m_hReadOnlyBitmapInfo.bmiHeader.biSizeImage = 0;
	m_hReadOnlyBitmapInfo.bmiHeader.biXPelsPerMeter = 0;
	m_hReadOnlyBitmapInfo.bmiHeader.biYPelsPerMeter = 0;
	m_hReadOnlyBitmapInfo.bmiHeader.biClrUsed = 0;
	m_hReadOnlyBitmapInfo.bmiHeader.biClrImportant = 0;

	ZeroMemory(&m_hWriteOnlyBitmapInfo, sizeof(m_hWriteOnlyBitmapInfo));
	m_hWriteOnlyBitmapInfo.bmiHeader.biSize = sizeof(m_hWriteOnlyBitmapInfo.bmiHeader);
	m_hWriteOnlyBitmapInfo.bmiHeader.biWidth = BufferWidth();
#ifdef TOP_DOWN_DIB
	m_hWriteOnlyBitmapInfo.bmiHeader.biHeight = ((long)BufferHeight() + 2);
#else
	m_hWriteOnlyBitmapInfo.bmiHeader.biHeight = -((long)BufferHeight() + 2);
#endif
	m_hWriteOnlyBitmapInfo.bmiHeader.biPlanes = 1;
	m_hWriteOnlyBitmapInfo.bmiHeader.biBitCount = (WORD)BitDepth();
	m_hWriteOnlyBitmapInfo.bmiHeader.biCompression = BI_RGB;
	//    m_hWriteOnlyBitmapInfo.bmiHeader.biCompression   = BI_BITFIELDS;
	m_hWriteOnlyBitmapInfo.bmiHeader.biSizeImage = 0;
	m_hWriteOnlyBitmapInfo.bmiHeader.biXPelsPerMeter = 0;
	m_hWriteOnlyBitmapInfo.bmiHeader.biYPelsPerMeter = 0;
	m_hWriteOnlyBitmapInfo.bmiHeader.biClrUsed = 0;
	m_hWriteOnlyBitmapInfo.bmiHeader.biClrImportant = 0;

	/*    if( BitDepth() == 16 )
		{
			((DWORD*)m_hReadOnlyBitmapInfo.bmiColors)[0] = 0x0000F800;
			((DWORD*)m_hReadOnlyBitmapInfo.bmiColors)[1] = 0x000007E0;
			((DWORD*)m_hReadOnlyBitmapInfo.bmiColors)[2] = 0x0000001F;
			((DWORD*)m_hWriteOnlyBitmapInfo.bmiColors)[0] = 0x0000F800;
			((DWORD*)m_hWriteOnlyBitmapInfo.bmiColors)[1] = 0x000007E0;
			((DWORD*)m_hWriteOnlyBitmapInfo.bmiColors)[2] = 0x0000001F;
		}
		else
		if( BitDepth() == 32 )
		{
			((DWORD*)m_hReadOnlyBitmapInfo.bmiColors)[0] = 0x00FF0000;
			((DWORD*)m_hReadOnlyBitmapInfo.bmiColors)[1] = 0x0000FF00;
			((DWORD*)m_hReadOnlyBitmapInfo.bmiColors)[2] = 0x000000FF;
			((DWORD*)m_hWriteOnlyBitmapInfo.bmiColors)[0] = 0x00FF0000;
			((DWORD*)m_hWriteOnlyBitmapInfo.bmiColors)[1] = 0x0000FF00;
			((DWORD*)m_hWriteOnlyBitmapInfo.bmiColors)[2] = 0x000000FF;
		}/**/
#endif // Double Bitmap

#ifdef UNDEFINED
	Windows 95 / 98: When the biCompression member is BI_BITFIELDS, the system
		supports only the following 16bpp color masks : A 5 - 5 - 5 16 - bit image, where the
		blue mask is 0x001F, the green mask is 0x03E0, and the red mask is 0x7C00;
	and a 5 - 6 - 5 16 - bit image, where the
		blue mask is 0x001F, the green mask is 0x07E0, and the red mask is 0xF800
#endif

#endif

} /* BitCanvas() */


/****************************************************************************
 *
 * ~BitCanvas
 *
 ****************************************************************************/
BitCanvas::~BitCanvas()
{
	m_hTransitionTable.TerminateThread();
	ReleaseBuffers();
} /* ~BitCanvas() */


/****************************************************************************
 *
 * ReleaseBuffers
 *
 ****************************************************************************/
void BitCanvas::ReleaseBuffers(void)
{
	m_pReadOnlyBuffer = NULL; /* aligned buffer */
	m_pWriteOnlyBuffer = NULL; /* aligned buffer */

#ifdef USE_BITMAP
	if (m_hDC != NULL)
	{
		DeleteDC(m_hDC);
		m_hDC = NULL;
	}
#ifdef USE_DOUBLE_BITMAP
	if (m_hDoubleBitmap != NULL)
	{
		DeleteObject(m_hDoubleBitmap);
		m_hDoubleBitmap = NULL;
	}
#else // Double Bitmap
	if (m_hReadOnlyBitmap != NULL)
	{
		DeleteObject(m_hReadOnlyBitmap);
		m_hReadOnlyBitmap = NULL;
	}
	if (m_hWriteOnlyBitmap != NULL)
	{
		DeleteObject(m_hWriteOnlyBitmap);
		m_hWriteOnlyBitmap = NULL;
	}
#endif // Double Bitmap
#else
	m_doubleBufferStorage.Reset();
#endif
}


/****************************************************************************
 *
 * SetOptimizationLevel
 *
 ****************************************************************************/
void BitCanvas::SetOptimizationLevel(const opt_level_t enumOptLevel)
{
	m_nDeltaOptimizationLevel = enumOptLevel;
}


/****************************************************************************
 *
 * Initialize
 *
 ****************************************************************************/
error_t BitCanvas::Initialize(void)
{
	const    MemoryAlignment nBytes_to_Align = MemoryAlignment::Bytes64;
	const    dword_t        nBytes_per_Pixel = BitDepth() / BITS_PER_BYTE;
	const    dword_t        nBuffer_Length = BufferWidth() * BufferHeight();
	const    dword_t        nCache_Size = m_dwCacheLength * sizeof(dword_t);
	const    dword_t        nBuffer_Size = nBuffer_Length * nBytes_per_Pixel
		+ nCache_Size;

#ifdef USE_BITMAP
	UINT    uiFlags = (BitDepth() == 8) ? DIB_PAL_COLORS : DIB_RGB_COLORS;
	//    uiFlags = DIB_RGB_COLORS;
	m_hDC = CreateCompatibleDC(NULL);
	//    DIB_PAL_COLORS
#ifdef USE_DOUBLE_BITMAP
	m_hDoubleBitmap = CreateDIBSection(m_hDC, &m_hDoubleBitmapInfo, uiFlags, (void**)&m_pWriteOnlyBuffer, NULL, 0);
	if (m_hDoubleBitmap == NULL)
		return ERR_MALLOC;

	m_pReadOnlyBuffer = &m_pReadBuffer8[BufferWidth() * (BufferHeight() + 2) * BitDepth() / BITS_PER_BYTE];

#else // Double Bitmap

	m_hWriteOnlyBitmap = CreateDIBSection(m_hDC, &m_hWriteOnlyBitmapInfo, uiFlags, (void**)&m_pWriteOnlyBuffer, NULL, 0);
	if (m_hWriteOnlyBitmap == NULL || m_pWriteOnlyBuffer == NULL)
		return ERR_NULL;

	m_hReadOnlyBitmap = CreateDIBSection(m_hDC, &m_hReadOnlyBitmapInfo, uiFlags, (void**)&m_pReadOnlyBuffer, NULL, 0);
	if (m_hReadOnlyBitmap == NULL || m_pReadOnlyBuffer == NULL)
		return ERR_MALLOC;
#endif // Double Bitmap

#else  // Use Bitmap

	error_t err;

	err = m_doubleBufferStorage.Allocate(
		2,
		nBuffer_Size,
		nBytes_to_Align);
	if (err != SUCCESS)
		return err;

	m_pReadOnlyBuffer = m_doubleBufferStorage.Page(0);
	m_pWriteOnlyBuffer = m_doubleBufferStorage.Page(1);

	// Be sure to initialize the extra line, the cache past the end that contains a COPY of the first line of pixels!
	memset(m_pReadOnlyBuffer, 0, nBuffer_Size);
	memset(m_pWriteOnlyBuffer, 0, nBuffer_Size);

#endif

	return SUCCESS;
}



/****************************************************************************
 *
 * FlipBuffers
 *
 ****************************************************************************/
void BitCanvas::FlipBuffers(void)
{
	void* tmpBuf;

	tmpBuf = m_pReadOnlyBuffer;
	m_pReadOnlyBuffer = m_pWriteOnlyBuffer;
	m_pWriteOnlyBuffer = tmpBuf;

#ifdef USE_BITMAP
#ifndef USE_DOUBLE_BITMAP
	tmpBuf = m_hReadOnlyBitmap;
	m_hReadOnlyBitmap = m_hWriteOnlyBitmap;
	m_hWriteOnlyBitmap = (HBITMAP)tmpBuf;
#endif
#endif

	//    this->Changed( 'Flip' );
}



/**
 * @brief Interpolates between two drawing aspect ratios.
 *
 * This version of SetDrawingAspect calculates an intermediate aspect ratio
 * based on the percentage provided, and chooses between two zoom modes.
 *
 * @param nAspect  - The first aspect ratio (if 0.0f, defaults to buffer aspect).
 * @param bZoom    - The zoom mode to use if nPercent < 0.5f.
 * @param nAspect2 - The second aspect ratio (if 0.0f, defaults to buffer aspect).
 * @param bZoom2   - The zoom mode to use if nPercent >= 0.5f.
 * @param nPercent - The weight (0.0 to 1.0) used to interpolate between nAspect and nAspect2.
 */
void BitCanvas::SetDrawingAspect(value_t nAspect, const bool bZoom, const value_t nAspect2, const bool bZoom2, const value_t nPercent)
{
	const value_t        nWidth = (value_t)BufferWidth();
	const value_t        nHeight = (value_t)BufferHeight();
	const value_t        nBufferAspect = nWidth / nHeight;
	const value_t nAs = nAspect == 0.0f ? nBufferAspect : nAspect;
	const value_t nAs2 = nAspect2 == 0.0f ? nBufferAspect : nAspect2;

	SetDrawingAspect(nAs + (nAs2 - nAs) * nPercent, nPercent < 0.5f ? bZoom : bZoom2);
}

/**
 * @brief Sets the drawing aspect ratio and scaling basis.
 *
 * This function sets the aspect ratio for drawing. The `bZoom` flag determines
 * whether the scaling dimension (used to normalize aspect-ratio-adjusted width)
 * is based on the maximum or minimum dimension of the buffer.
 *
 * @param nAspect - The aspect ratio to use (if 0.0f, defaults to the buffer's native aspect ratio).
 * @param bZoom   - If true, uses the maximum buffer dimension as the scaling basis;
 *                  if false, uses the minimum buffer dimension.
 */
void BitCanvas::SetDrawingAspect(value_t nAspect, const bool bZoom)
{
	const value_t        nWidth = (value_t)BufferWidth();
	const value_t        nHeight = (value_t)BufferHeight();
	// It is the dimension used to normalize the aspect-ratio-adjusted width.
	const value_t        nScaleDimention = (value_t)(bZoom ? (max(BufferWidth(), BufferHeight())) : (min(BufferWidth(), BufferHeight())));

	// nAspect is a term with units   width/height
	// so to compare screenwidth and screen height, you have to convert the units to match
	// screenwidth/aspect == screenheight


	if (nAspect == 0.0f)
		nAspect = nWidth / nHeight;


	/* Jared's way            */   /*     Andy's way            */
	if (bZoom ? (nAspect > nWidth / nHeight) : (nAspect <= nWidth / nHeight))
	{
		m_nWidthFactor = 0.5f * nHeight * nAspect;
		m_nHeightFactor = 0.5f * nHeight;
	}
	else
	{
		m_nWidthFactor = 0.5f * nWidth;
		m_nHeightFactor = 0.5f * nWidth / nAspect;
	}



	/*
		m_visibleX.SetBounds( 0.0f, (value_t)(BufferWidth()  - 1) );
		m_visibleY.SetBounds( 0.0f, (value_t)(BufferHeight() - 1) );
	//    m_visibleX.SetInterval( 0, min(m_pBitCanvas->BufferWidth(), m_pBitCanvas->BufferHeight()) );
	//    m_visibleY.SetInterval( 0, min(m_pBitCanvas->BufferWidth(), m_pBitCanvas->BufferHeight()) );

	//    /*
	//     * why is this right again?  I need to verify its correctness.
	//     *
	//     * It's wrong, it should be based on SCREEN dimensions and aspect
	//     * /
		m_logicalX.SetBounds( -(value_t)BufferWidth()  * 1.0f / (value_t)min(BufferWidth(), BufferHeight()),
							   (value_t)BufferWidth()  * 1.0f / (value_t)min(BufferWidth(), BufferHeight()) );
		m_logicalY.SetBounds( -(value_t)BufferHeight() * 1.0f / (value_t)min(BufferWidth(), BufferHeight()),
							   (value_t)BufferHeight() * 1.0f / (value_t)min(BufferWidth(), BufferHeight()) );
	/**/
	m_logicalX.SetBounds(-(value_t)BufferWidth() / nAspect / nScaleDimention,
		(value_t)BufferWidth() / nAspect / nScaleDimention);
	m_logicalY.SetBounds(-(value_t)BufferHeight() / nAspect / nScaleDimention,
		(value_t)BufferHeight() / nAspect / nScaleDimention);
}


#ifdef UNDEFINED
/****************************************************************************
 *
 * CopyLastLine - generic copy last line
 *
 ****************************************************************************/
void BitCanvas::CopyLastLine(void)
{
	BYTE* srcBuffer;
	BYTE* dstBuffer;
	DWORD i;
	const DWORD lnStop = (m_nBufferWidth + 1) * m_nBitDepth / BITS_PER_BYTE;

	srcBuffer = m_pWriteBuffer8;
	dstBuffer = m_pWriteBuffer8 +
		m_nBufferWidth * m_nBufferHeight * BitDepth() / BITS_PER_BYTE;
	for (i = 0; i < lnStop; i++)
		*dstBuffer++ = *srcBuffer++;
}
#endif


#ifdef UNDEFINED
/****************************************************************************
 *
 * CopyLastLine - generic copy last line
 *
 ****************************************************************************/
void BitCanvas::CopyLastLine(void)
{
	/*    static const DWORD nBufferLength = m_nBufferWidth * m_nBufferHeight * BitDepth() / BITS_PER_BYTE;
		DWORD *srcBuffer;
		DWORD *dstBuffer;
		DWORD i;

		srcBuffer = (DWORD*)m_pWriteBuffer8;
		dstBuffer = (DWORD*)(m_pWriteBuffer8 + nBufferLength);
		for( i = m_nCacheLength; i != 0; i-- )
			*dstBuffer++ = *srcBuffer++;

		/**/

	DWORD* srcBuffer = (DWORD*)m_pWriteBuffer8;
	DWORD* dstBuffer = (DWORD*)(m_pWriteBuffer8 + m_nBufferByteLength);
	DWORD i;

	for (i = m_nCacheLength; i != 0; i--)
		*dstBuffer++ = *srcBuffer++;
}
#endif


#ifdef USE_BITMAP
/****************************************************************************
 *
 * CopyTo - BitBlit'er... why won't it work correctly?
 *
 ****************************************************************************/
void BitCanvas::CopyTo(const DWORD nWidth,
	const DWORD nHeight,
	HDC hDC)
{
	HPALETTE    hPalette = CreatePalette(PGetPalette());
	SelectObject(m_hDC, m_hReadOnlyBitmap);  /* SHOULD CHECK FOR ERROR */
	//    SelectObject( m_hDC, m_hWriteOnlyBitmap );  /* SHOULD CHECK FOR ERROR */
	SelectPalette(m_hDC, hPalette, FALSE);
	RealizePalette(m_hDC);
	BitBlt(hDC, (nWidth - BufferWidth()) / 2, (nHeight - BufferHeight()) / 2, BufferWidth(), BufferHeight(), m_hDC, 0, 0, SRCCOPY);
	DeleteObject(hPalette);
}
#endif

/****************************************************************************
 *
 * CopyTo - copy format router
 *
 ****************************************************************************/
void BitCanvas::CopyTo(void* lpSurface,
	const dword_t nWidth,
	const dword_t nHeight,
	const dword_t nPitch,
	const dword_t nPixelFormat)
{
	const    dword_t    nPixelWidth = nPitch / (nPixelFormat + 1);
	const    dword_t    nDeadSpace = nPixelWidth - m_dwBufferWidth;
	const    dword_t    nStartOffset = (
		nPixelWidth * (nHeight - m_dwBufferHeight) +
		(nWidth - m_dwBufferWidth)
		) >> 1;
	void* lpSurfaceStart = ((byte_t*)lpSurface) +
		nStartOffset * (nPixelFormat + 1);


#ifndef UNDEFINED
	if (BitDepth() == (nPixelFormat + 1) * BITS_PER_BYTE)
	{
		this->CopyToSameBitdepth(lpSurfaceStart, nPitch);
	}
	else
#endif

		switch (nPixelFormat)
		{
		case 0:
			this->CopyTo8(lpSurfaceStart, nDeadSpace);
			break;
		case 1:
			this->CopyTo16(lpSurfaceStart, nDeadSpace);
			break;
		case 2:
			this->CopyTo24(lpSurfaceStart, nDeadSpace);
			break;
		case 3:
			this->CopyTo32(lpSurfaceStart, nDeadSpace);
			break;
		default: /* what should default do? */
			break;
		}
}


/****************************************************************************
 *
 * SetDelta -
 *
 ****************************************************************************/
error_t    BitCanvas::SetDelta(DeltaField* pDelta)
{
	error_t err;

	/*
	 * thread should not be busy if m_pDelta is NULL, but I'll check first just in case
	 */
	if (m_hTransitionTable.IsBusy())
		return ERR_THREADBUSY;

	if (pDelta == NULL)
		return ERR_NULL;
	//        DumpToFile( "error.txt", ErrorString(ERR_NULL), "\n" );

	if (m_pDelta == NULL)
		err = m_hTransitionTable.Initialize(pDelta);
	else
		err = m_hTransitionTable.ScheduleTween(0, m_pDelta, pDelta); /* MUST CHANGE THE HARDCODED CONSTANT!
																		* 0 uses default
																		*/


	if (err == SUCCESS)
		m_pDelta = pDelta;

	return err;
}


/****************************************************************************
 *
 * DoDelta - delta field optimization dispatch router
 *
 ****************************************************************************/
void BitCanvas::DoDelta(const PIXELMAP* lpTransitionTable)
{
	SynchronizeReadBufferCache();

	switch (m_nDeltaOptimizationLevel)
	{
	case OL_CPP:
		this->DoDelta_cpp(lpTransitionTable);
		break;
	case OL_x86:
		this->DoDelta_x86(lpTransitionTable);
		break;
	case OL_MMX:
		this->DoDelta_MMX(lpTransitionTable);
		break;
	case OL_SSE2:
		this->DoDelta_SSE2(lpTransitionTable);
		break;
	case OL_SSE3:
		this->DoDelta_SSE3(lpTransitionTable);
		break;
	case OL_SSSE3:
		this->DoDelta_SSSE3(lpTransitionTable);
		break;
	case OL_SSE41:
		this->DoDelta_SSE41(lpTransitionTable);
		break;
	case OL_AVX2:
		this->DoDelta_AVX2(lpTransitionTable);
		break;
	//case OL_AVX512_Foundation:
	case OL_AVX512BW:
		this->DoDelta_AVX512(lpTransitionTable);
		break;
	case OL_PRESET7:
		this->DoDelta_Preset7(lpTransitionTable);
		break;
	case OL_PRESET8:
		this->DoDelta_Preset8(lpTransitionTable);
		break;
	case OL_PRESET9:
		this->DoDelta_Preset9(lpTransitionTable);
		break;
	default:  /* what should default do? */
		break;
	}

	SynchronizeWriteBufferCache();
}

/****************************************************************************
 *
 * For each optimization level, default to the next lower optimization,
 * so derived classes only need to define supported implementations
 * and the best one will automatically run.
 *
 ****************************************************************************/
void BitCanvas::DoDelta_x86(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_cpp(lpTransitionTable);
}
void BitCanvas::DoDelta_MMX(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_x86(lpTransitionTable);
}
void BitCanvas::DoDelta_SSE2(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_MMX(lpTransitionTable);
}
void BitCanvas::DoDelta_SSE3(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_SSE2(lpTransitionTable);
}
void BitCanvas::DoDelta_SSSE3(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_SSE3(lpTransitionTable);
}
void BitCanvas::DoDelta_SSE41(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_SSSE3(lpTransitionTable);
}
void BitCanvas::DoDelta_AVX2(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_SSE41(lpTransitionTable);
}
void BitCanvas::DoDelta_AVX512(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_AVX2(lpTransitionTable);
}
void BitCanvas::DoDelta_Preset7(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_cpp(lpTransitionTable);
}
void BitCanvas::DoDelta_Preset8(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_cpp(lpTransitionTable);
}
void BitCanvas::DoDelta_Preset9(const PIXELMAP* lpTransitionTable)
{
	this->DoDelta_cpp(lpTransitionTable);
}

#ifdef UNDEFINED
/****************************************************************************
 *
 * PlotLineBresenham -
 *
 ****************************************************************************/
void    BitCanvas::PlotLineBresenham(
	long x0,
	long y0,
	const long x1,
	long y1,
	const BYTE color)
{
	long dy = y1 - y0;
	long dx = x1 - x0;
	long stepx, stepy;

	if (dy < 0L) { dy = -dy;  stepy = -1L; }
	else { stepy = 1L; }
	if (dx < 0L) { dx = -dx;  stepx = -1L; }
	else { stepx = 1L; }
	dy <<= 1;                                                  // dy is now 2*dy
	dx <<= 1;                                                  // dx is now 2*dx

	PutPixel(x0, y0, color);
	if (dx > dy) {
		long fraction = dy - (dx >> 1);                         // same as 2*dy - dx
		while (x0 != x1) {
			if (fraction >= 0L) {
				y0 += stepy;
				fraction -= dx;                                // same as fraction -= 2*dx
			}
			x0 += stepx;
			fraction += dy;                                    // same as fraction -= 2*dy
			PutPixel(x0, y0, color);
		}
	}
	else {
		long fraction = dx - (dy >> 1);
		while (y0 != y1) {
			if (fraction >= 0L) {
				x0 += stepx;
				fraction -= dy;
			}
			y0 += stepy;
			fraction += dx;
			PutPixel(x0, y0, color);
		}
	}
}
#endif

/**
 * @brief Draws a line segment using Bresenham's line-drawing algorithm.
 *
 * Plots a line from (x0, y0) to (x1, y1) using integer-only arithmetic to
 * determine the closest pixel coordinates, ensuring high performance by
 * avoiding floating-point operations.
 *
 * This implementation supports all slopes (horizontal, vertical, and diagonal).
 * For optimization, it converts 2D coordinates into a 1D linear buffer offset
 * to minimize multiplication operations within the drawing loop. Coordinates
 * falling outside the canvas boundaries are clipped.
 *
 * @param[in] x0    - The starting X-coordinate.
 * @param[in] y0    - The starting Y-coordinate.
 * @param[in] x1    - The ending X-coordinate.
 * @param[in] y1    - The ending Y-coordinate.
 * @param[in] color - The color value used to draw the line.
 *
 * @note Vertical positions are handled as absolute buffer offsets to
 *       minimize multiplication; the drawable area is constrained by
 *       BufferWidth() and BufferHeight().
 */
void BitCanvas::PlotLineBresenham(
	long x0,
	long y0,
	const long x1,
	long y1,
	const byte_t color)
{
	static const long buffer_width = BufferWidth();
	static const long buffer_length = buffer_width * (BufferHeight() - 1);
	long dy = y1 - y0;
	long dx = x1 - x0;
	long stepx, stepy;

	if (dy < 0L) { dy = -dy;  stepy = -buffer_width; }
	else { stepy = buffer_width; }
	if (dx < 0L) { dx = -dx;  stepx = -1L; }
	else { stepx = 1L; }
	dy <<= 1;
	dx <<= 1;

	y0 *= buffer_width;
	y1 *= buffer_width;
	if (y0 >= 0L && x0 >= 0L && y0 < buffer_length && x0 < buffer_width)
		PutPixel(x0 + y0, color);
	if (dx > dy) {
		long fraction = dy - (dx >> 1);
		while (x0 != x1) {
			if (fraction >= 0L) {
				y0 += stepy;
				fraction -= dx;
			}
			x0 += stepx;
			fraction += dy;
			if (y0 >= 0L && x0 >= 0L && y0 < buffer_length && x0 < buffer_width)
				PutPixel(x0 + y0, color);
		}
	}
	else {
		long fraction = dx - (dy >> 1);
		while (y0 != y1) {
			if (fraction >= 0L) {
				x0 += stepx;
				fraction -= dy;
			}
			y0 += stepy;
			fraction += dx;
			if (y0 >= 0L && x0 >= 0L && y0 < buffer_length && x0 < buffer_width)
				PutPixel(x0 + y0, color);
		}
	}
}



/**
 * @brief Plots a thick line using the Bresenham algorithm.
 *
 * This function implements a thick-line version of the Bresenham line-drawing
 * algorithm, allowing for a specified line width. It calculates the line
 * path and applies a brush-like thickness or offset to create a thicker stroke.
 *
 * @param x0 Starting - x-coordinate of the line.
 * @param y0 Starting - y-coordinate of the line.
 * @param x1 Ending   - x-coordinate of the line.
 * @param y1 Ending   - y-coordinate of the line.
 * @param line_width  - The thickness (width) of the line in pixels.
 * @param color       - The palette index of the color to use for drawing the line.
 *
 * @note Vertical positions are handled as absolute buffer offsets to
 *       minimize multiplication; the drawable area is constrained by
 *       BufferWidth() and BufferHeight().
 */
void BitCanvas::PlotLineBresenhamThick(
	long x0,
	long y0,
	long x1,
	long y1,
	const long line_width,
	const byte_t color)
{
	static const long buffer_width = BufferWidth();
	static const long buffer_length = buffer_width * (BufferHeight() - 1);
	const long half_width = line_width >> 1;
	long dy = y1 - y0;
	long dx = x1 - x0;
	long stepx, stepy;
	long lw;

	if (dy < 0L) { dy = -dy;  stepy = -buffer_width; }
	else { stepy = buffer_width; }
	if (dx < 0L) { dx = -dx;  stepx = -1L; }
	else { stepx = 1L; }
	dy <<= 1;
	dx <<= 1;

	y0 *= buffer_width;
	y1 *= buffer_width;
	if (dx > dy) { /* slope < 1... loop across x */
		long xi = x0;
		long yi = y0;
		long xf = x1;
		long yf = y1;

		for (lw = -half_width; lw < half_width; lw++)
		{
			long fraction = dy - (dx >> 1);
			x0 = xi;
			y0 = yi + lw * buffer_width;
			x1 = xf;
			y1 = yf + lw * buffer_width;
			while (x0 != x1) {
				if (fraction >= 0L) {
					y0 += stepy;
					fraction -= dx;
				}
				x0 += stepx;
				fraction += dy;
				if (y0 >= 0L && x0 >= 0L && y0 < buffer_length && x0 < buffer_width)
					PutPixel(x0 + y0, color);
			}
		}

	}
	else { /* slope >= 1... loop across y */
		long base;
		long offset;
		long fraction = dx - (dy >> 1);
		while (y0 != y1) {
			if (fraction >= 0L) {
				x0 += stepx;
				fraction -= dy;
			}
			y0 += stepy;
			fraction += dx;
#ifdef UNDEFINED
			if (y0 >= 0L && x0 >= 0L + half_width && y0 < buffer_length && x0 < buffer_width - half_width)
				//            PutPixel( x0+y0, color );
				PutPixel((DWORD)(x0 + y0 - half_width), (WORD)line_width, (BYTE)color);
#else
			if (y0 >= 0L && y0 < buffer_length && x0 > -half_width && x0 < buffer_width + half_width)
				for (base = x0 + y0, offset = -half_width; offset <= half_width; offset++)
				{
					if (x0 + offset > 0 && x0 + offset < buffer_width)
						PutPixel(base + offset, color);
				}

#endif
		}
	}
}


//#define USE_INTERVAL
#ifdef USE_INTERVAL
/* version from before using aspect */



/****************************************************************************
 *
 * DrawLine -
 *
 ****************************************************************************/
void    BitCanvas::DrawLine(const value_t x1,
	const value_t y1,
	const value_t x2,
	const value_t y2,
	const value_t line_width,
	const value_t color)
{
	const value_t   fX1 = m_visibleX[m_logicalX.Normalize(x1)];
	const value_t   fY1 = m_visibleY[m_logicalY.Normalize(y1)];
	const value_t   fX2 = m_visibleX[m_logicalX.Normalize(x2)];
	const value_t   fY2 = m_visibleY[m_logicalY.Normalize(y2)];

	const long   lX1 = (long)(fX1 + 0.5f);
	const long   lY1 = (long)(fY1 + 0.5f);
	const long   lX2 = (long)(fX2 + 0.5f);
	const long   lY2 = (long)(fY2 + 0.5f);


	const long   change_in_x = lX2 - lX1;
	const long   change_in_y = lY2 - lY1;

	const long half_width = ((long)line_width) >> 1;
	const long start_width = -half_width - (((long)line_width) & 1);

	long lWidth;

	BYTE q;

	/*
	 * Don't try to draw lines that don't even enter the screen
	 */
	if ((lY1 < 0L && lY2 < 0L)
		|| (lX1 < 0L && lX2 < 0L)
		|| (lY1 > (long)BufferHeight() && lY2 > (long)BufferHeight())
		|| (lX1 > (long)BufferWidth() && lX2 > (long)BufferWidth())
		)
		return;


	if (color >= 1.0f)
		q = 255;
	else if (color <= 0.0f)
		q = 0;
	else
		q = (BYTE)(color * 255.0f + 0.5f);

#ifndef FORCE_LINE_WIDTH_TO_1
	if (line_width >= 1.5f)
	{
		PlotDot(fX1, fY1, line_width, color);
		//        PlotDot( fX2, fY2, line_width, color );
#ifdef UNDEFINED
		if (labs(change_in_y) > labs(change_in_x))
			for (lWidth = start_width; lWidth < half_width; lWidth++)
				PlotLineBresenham(lX1 + lWidth, lY1, lX2 + lWidth, lY2, q);
		else
			for (lWidth = start_width; lWidth < half_width; lWidth++)
				PlotLineBresenham(lX1, lY1 + lWidth, lX2, lY2 + lWidth, q);
#else
		PlotLineBresenhamThick(lX1, lY1, lX2, lY2, (long)(line_width + 0.5f), q);
#endif
	}
	else
#endif  /* FORCE_LINE_WIDTH_TO_1 */
		PlotLineBresenham(lX1, lY1, lX2, lY2, q);

}



/****************************************************************************
 *
 * DrawDot - need to optimize this to go a lot faster... or draw lines with something else
 *
 ****************************************************************************/
void    BitCanvas::DrawDot(const value_t x,
	const value_t y,
	const value_t dot_size,
	const value_t color)
{
	this->PlotDot(m_visibleX[m_logicalX.Normalize(x)],
		m_visibleY[m_logicalY.Normalize(y)],
		dot_size * m_nLineWidthFactor,
		color);
}

#else // USE_INTERVAL
/****************************************************************************
 *
 * DrawLine -
 *
 ****************************************************************************/
void    BitCanvas::DrawLine(const value_t x1,
	const value_t y1,
	const value_t x2,
	const value_t y2,
	const value_t line_width_parameter,
	const value_t color)
{
	const value_t   fX1 = m_dwHalfWidth + x1 * m_nWidthFactor;
	const value_t   fY1 = m_dwHalfHeight + y1 * m_nHeightFactor;
	const value_t   fX2 = m_dwHalfWidth + x2 * m_nWidthFactor;
	const value_t   fY2 = m_dwHalfHeight + y2 * m_nHeightFactor;

	const long   lX1 = (long)(fX1 + 0.5f);
	const long   lY1 = (long)(fY1 + 0.5f);
	const long   lX2 = (long)(fX2 + 0.5f);
	const long   lY2 = (long)(fY2 + 0.5f);


	//const long   change_in_x = lX2 - lX1;
	//const long   change_in_y = lY2 - lY1;

	const value_t   line_width = line_width_parameter * m_nLineWidthFactor;
	//const long half_width = ((long)line_width) >> 1;
	//const long start_width = -half_width - (((long)line_width) & 1);

	//    long lWidth;

	byte_t q;

	/*
	 * Don't try to draw lines that don't even enter the screen
	 */
	if ((lY1 < 0L && lY2 < 0L)
		|| (lX1 < 0L && lX2 < 0L)
		|| (lY1 > (long)BufferHeight() && lY2 > (long)BufferHeight())
		|| (lX1 > (long)BufferWidth() && lX2 > (long)BufferWidth())
		)
		return;


	if (color >= 1.0f)
		q = 255;
	else if (color <= 0.0f)
		q = 0;
	else
		q = (byte_t)(color * 255.0f + 0.5f);

#ifndef FORCE_LINE_WIDTH_TO_1
	if (line_width >= 1.5f)
	{
		PlotDot(fX1, fY1, line_width, color);
		//        PlotDot( fX2, fY2, line_width, color );
#ifdef UNDEFINED
		if (labs(change_in_y) > labs(change_in_x))
			for (lWidth = start_width; lWidth < half_width; lWidth++)
				PlotLineBresenham(lX1 + lWidth, lY1, lX2 + lWidth, lY2, q);
		else
			for (lWidth = start_width; lWidth < half_width; lWidth++)
				PlotLineBresenham(lX1, lY1 + lWidth, lX2, lY2 + lWidth, q);
#else
		PlotLineBresenhamThick(lX1, lY1, lX2, lY2, (long)(line_width + 0.5f), q);
#endif
	}
	else
#endif  /* FORCE_LINE_WIDTH_TO_1 */
		PlotLineBresenham(lX1, lY1, lX2, lY2, q);

}



/****************************************************************************
 *
 * DrawDot - need to optimize this to go a lot faster... or draw lines with something else
 *
 ****************************************************************************/
void    BitCanvas::DrawDot(const value_t x,
	const value_t y,
	const value_t dot_size,
	const value_t color)
{
	this->PlotDot(m_dwHalfWidth + x * m_nWidthFactor,
		m_dwHalfHeight + y * m_nHeightFactor,
		dot_size * m_nLineWidthFactor,
		color);
}

#endif // USE_INTERVAL

#ifndef UNDEFINED
/****************************************************************************
 *
 * PlotDot - need to reduce the confusing junk code
 *
 ****************************************************************************/
void    BitCanvas::PlotDot(const value_t x,
	const value_t y,
	const value_t dot_size,
	const value_t color)
{
	const long  lX = (long)(x + 0.5f);
	const long  lY = (long)(y + 0.5f);
	const long  dot_diameter = (long)(dot_size);
	const long  dot_odd = dot_diameter & 1L;
	const long  dot_radius = (dot_diameter >> 1) + dot_odd;
	const long  dot_radius_squared = dot_radius * (dot_radius + 1L - dot_odd);

	long    lpy;
	long    lpy_squared;
	long    ipx;
	long    slice_width;

	byte_t    q;

	if (color >= 1.0f)
		q = 255;
	else if (color <= 0.0f)
		q = 0;
	else
		q = (byte_t)(color * 255.0f + 0.5f);


#ifndef FORCE_LINE_WIDTH_TO_1
	/*
	 * if the rounded dot size would be at least 2, draw it as a circle,
	 * else just draw the single pixel
	 */
	if (dot_diameter > 1L)
	{
		for (lpy = -dot_radius + dot_odd; lpy < dot_radius; lpy++)
		{
			lpy_squared = (lpy + ((dot_odd == 0L && lpy > 0L) ? 1L : 0L));
			lpy_squared *= lpy_squared;

			LONG_SQRT_X2(dot_radius_squared - lpy_squared, slice_width);

			if (dot_diameter == 6L && slice_width == 3L)
			{
				ipx = 2L;
				slice_width++;
			}
			else
				if (dot_diameter == 3L && lpy != 0L)
				{
					ipx = 0L;
					slice_width = 1L;
				}
				else
				{
					ipx = (slice_width - dot_odd) >> 1;
					slice_width = (ipx << 1) + dot_odd; /* this looks idiotic, but that's what makes it work */
				}

			this->PutPixel((lX - ipx), (lY + lpy), (word_t)slice_width, q);
		}
	}
	else
#endif  /* FORCE_LINE_WIDTH_TO_1 */
		/*
		 * should it not draw if the size is negative?
		 */
		this->PutPixel(lX, lY, q);

}
#endif

#ifdef UNDEFINED
/****************************************************************************
 *
 * PlotDot - need to optimize this to go a lot faster... or draw lines with something else
 *
 ****************************************************************************/
void	BitCanvas::PlotDot(const value_t x,
	const value_t y,
	const value_t dot_size,
	const value_t color)
{
	//	const WORD	dot_diameter = (WORD)floor(dot_size + 0.5f);
	const value_t	radius = dot_size / 2.0f;
	const value_t	radiusSquared = radius * radius;

	const	long yStart = (long)ceil(-radius);
	const	long yEnd = (long)ceil(radius);
	value_t	dx;
	long	lpy;
	long	ipx;
	//	long	ipy;

	BYTE	q;

	if (color >= 1.0f)
		q = 255;
	else if (color <= 0.0f)
		q = 0;
	else
		q = (BYTE)(color * 255.0f + 0.5f);


	/*
	 * if the rounded dot size would be at least 2, draw it as a circle,
	 * else just draw the single pixel
	 */
	if (dot_size >= 1.5f)
	{
		for (lpy = -(long)radius; lpy < radius; lpy++)
		{
			dx = (value_t)sqrt(radiusSquared - lpy * lpy);

			ipx = (long)floor(dx);

			this->PutPixel(
				(long)(x - ipx),
				(long)(y - lpy),
				(WORD)(ipx << 1),
				q);
		}
	}
	else
		/*
		 * should it not draw if the size is negative?
		 */
		this->PutPixel((long)floor(x), (long)floor(y), q);
}
#endif

/****************************************************************************
 *
 * SetPalette -
 *
 ****************************************************************************/
error_t    BitCanvas::SetPalette(Palette* pPalette)
{
	return m_pPalette.Initialize(pPalette);
}


/****************************************************************************
 *
 * SetPalette -
 *
 ****************************************************************************/
error_t    BitCanvas::SetPalette(Palette* pPalette1, Palette* pPalette2, const value_t nPercent)
{
	return m_pPalette.Initialize(pPalette1, pPalette2, nPercent);
}



















/****************************************************************************
 ****************************************************************************
 *
 * BitCanvas8
 *
 ****************************************************************************
 ****************************************************************************/

 /****************************************************************************
  *
  * BitCanvas8
  *
  ****************************************************************************/
BitCanvas8::BitCanvas8(const dword_t dwWidth, const dword_t dwHeight,
	const TWEENDESCRIPTION& td)
	: BitCanvas(dwWidth, dwHeight, 8, td)
{
}


/****************************************************************************
 *
 * PutPixel
 *
 ****************************************************************************/
void BitCanvas8::PutPixel(const dword_t pixelOffset, const byte_t color)
{
	m_pWriteBuffer8[pixelOffset] = color;
}

/****************************************************************************
 *
 * PutPixel
 *
 ****************************************************************************/
void BitCanvas8::PutPixel(const dword_t pixelOffset, const word_t pixel_width, const byte_t color)
{
	word_t    i;

	for (i = 0; i < pixel_width; i++)
		m_pWriteBuffer8[pixelOffset + i] = color;
}



/****************************************************************************
 *
 * GetPixel
 *
 ****************************************************************************/
dword_t BitCanvas8::GetPixel(const dword_t pixelOffset)
{
	return m_pReadBuffer8[pixelOffset];
}



// Don't need OKLab interpolation because it's COLOR INDEXES not color values in a color space.... maybe consider using OKLab for 16/32bit color???

/*
Function	Read Method				Math Approach				Loop Structure
DoDelta_cpp	4 separate BYTE reads	(p1+p2+p3+p4) DECAY8		Nested for (H × W)
DoDelta_x86	2 WORD reads			Bitmasking -> DECAY8		Single do-while
DoDelta_MMX	2 WORD reads			Bitmasking -> decay256[]	Single do-while
*/

// DISPATCH:

void BitCanvas8::DoDelta_cpp(const PIXELMAP* lpTransitionTable)
{
	DoDelta_cpp_BASELINE(lpTransitionTable);
}

void BitCanvas8::DoDelta_x86(const PIXELMAP* lpTransitionTable)
{
	DoDelta_cpp_OPTIMIZED(lpTransitionTable);
}

void BitCanvas8::DoDelta_MMX(const PIXELMAP* lpTransitionTable)
{
	DoDelta_cpp_historicalExperiment(lpTransitionTable);
}

void BitCanvas8::DoDelta_SSE2(const PIXELMAP* lpTransitionTable)
{
	DoDelta_SSE2_experiment102b(lpTransitionTable);
}

void BitCanvas8::DoDelta_AVX2(const PIXELMAP* lpTransitionTable)
{
	DoDelta_AVX2_experiment106d(lpTransitionTable);
}

void BitCanvas8::DoDelta_AVX512(const PIXELMAP* lpTransitionTable)
{
	DoDelta_AVX2(lpTransitionTable);
}


// IMPLEMENTATIONS:

/****************************************************************************
 * @brief This is a baseline/REFERENCE implementation of the straightforward
 * algorithm for 8bit color.
 *
 * I expect to use one of the more optimized implementations.
 *
 * pre: delta fields are precalculated
 *
 ****************************************************************************/
void BitCanvas8::DoDelta_cpp_BASELINE(const PIXELMAP* lpTransitionTable)
{
	dword_t  pixelOffset = 0;
	dword_t  width;
	dword_t  height;
	dword_t  pixel, pixel3;
	byte_t  p1, p2, p3, p4;

	for (height = 0; height < m_dwBufferHeight; height++)
	{
		for (width = 0; width < m_dwBufferWidth; width++)
		{
#ifndef NO_ANTIALIASING
			pixel = lpTransitionTable[pixelOffset];
			pixel3 = pixel + m_dwBufferWidth;
			p1 = m_pReadBuffer8[pixel];
			p2 = m_pReadBuffer8[pixel + 1];
			p3 = m_pReadBuffer8[pixel3];
			p4 = m_pReadBuffer8[pixel3 + 1];

			m_pWriteBuffer8[pixelOffset] = (p1 + p2 + p3 + p4) DECAY8;
#else
			m_pWriteBuffer8[pixelOffset] = m_pReadBuffer8[lpTransitionTable[pixelOffset]];
#endif

			pixelOffset++;
		}
	}
}

/****************************************************************************
 *
 * @brief DEFAULT for 8bit color
 *
 * I tried coding x86 assembly by hand, but I found that the compiler is much
 * better then me at assembly optimization, but I did optimize this code by
 * looking at the disassembly, identified points that could be faster, and
 * then tweaked code in the corresponding area to influence the generated code.
 *
 * Of course, measuring performance and only keeping tweaks that actually had a benefit.
 *
 ****************************************************************************/
void BitCanvas8::DoDelta_cpp_OPTIMIZED(const PIXELMAP* lpTransitionTable)
{
	dword_t  pixelOffset = 0;
	dword_t  p1, p2;
	dword_t  pixel, pixel3;
	byte_t*  pReadBuffer = m_pReadBuffer8;
	byte_t*  pWriteBuffer = m_pWriteBuffer8;

	do
	{
		pixel = lpTransitionTable[pixelOffset];
		pixel3 = pixel + m_dwBufferWidth; // faster than using local, becaus it's already CONST
		pixel = *(word_t*)(&(pReadBuffer[pixel]));
		pixel3 = *(word_t*)(&(pReadBuffer[pixel3]));

		p1 = (pixel & 0x00FF) + (pixel3 & 0x00FF);

		p2 = (pixel & 0xFF00) + (pixel3 & 0xFF00);

		/* decay the buffer (ie: make it slightly darker than the average) */
		p1 = (p1 + (p2 >> 8)) DECAY8;

		//m_pWriteBuffer8[pixelOffset] = (BYTE)p1;
		pWriteBuffer[pixelOffset] = (byte_t)p1;

#if 0
#if EXTREME_DEBUGGING
		/* DEBUG CODE, REMOVE IMMEDIATELY */
		if (p1 > 255)
			DumpToFile("error.txt", p1, "\n");
		//pWriteBuffer[pixelOffset] = (pixelOffset & 0x1) ? 255 : 0;
#endif
#endif

		pixelOffset++;
	} while (pixelOffset < m_dwBufferByteLength);
}

/****************************************************************************
 *
 * @brief EXPERIMENTAL, place to explore potential optimizations;
 * NOT actually tied to MMX intrinsics/assembly
 *
 * cpp_OPTIMIZED and experiment1 are nearly identical — both use packed WORD loads.
 * The divergence is in the final decay step: cpp_OPTIMIZED keeps the same DECAY8 formula
 * while "experiment1" swaps it for a simpler >> 2 shift plus a saturation table lookup
 * that avoids overflow issues without branches.
 *
 ****************************************************************************/
void BitCanvas8::DoDelta_cpp_historicalExperiment(const PIXELMAP* lpTransitionTable)
{
	dword_t  pixelOffset = 0;
	dword_t  p1, p2;
	dword_t  pixel, pixel3;
	byte_t*  pReadBuffer = m_pReadBuffer8;
	byte_t*  pWriteBuffer = m_pWriteBuffer8;

	do
	{
		pixel = lpTransitionTable[pixelOffset];
		pixel3 = pixel + m_dwBufferWidth; // faster than using local, because it's already CONST
		pixel = *(word_t*)(&(pReadBuffer[pixel]));
		pixel3 = *(word_t*)(&(pReadBuffer[pixel3]));

		p1 = (pixel & 0x00FF) + (pixel3 & 0x00FF);

		p2 = (pixel & 0xFF00) + (pixel3 & 0xFF00);

		//p1 = (p1 + (p2 >> 8)) DECAY8;
		p1 = (p1 + (p2 >> 8)) >> 2;

#if 0
#if EXTREME_DEBUGGING
		/* DEBUG CODE, REMOVE IMMEDIATELY */
		if (p1 > 255)
			DumpToFile("error.txt", p1, "\n");
		//pWriteBuffer[pixelOffset] = (pixelOffset & 0x1) ? 255 : 0;
#endif
#endif

		/* decay the buffer (ie: make it slightly darker than the average) */
		//m_pWriteBuffer8[pixelOffset] = (BYTE)p1;
		pWriteBuffer[pixelOffset] = decay256[p1];

		pixelOffset++;
	} while (pixelOffset < m_dwBufferByteLength);
}


/******************************************************************************

BitCanvas SIMD Taxonomy / Glossary
==================================

This taxonomy defines the terminology used throughout the BitCanvas
SIMD experiment notebooks.

The purpose is to establish a consistent vocabulary for discussing
algorithm structure, dataflow organization strategies, throughput,
arithmetic strategies, performance characteristics, and experiment lineage.


Pipeline Concepts
-----------------

GAST

	Every BitCanvas SIMD implementation can be viewed as four
	pipeline stages:

		Gather
		Arithmetic
		Store
		Tail

	Ideally each stage is encapsulated within its own function
	or method so the stages can be validated, benchmarked, and
	mixed independently for experimentation.


Gather

	Reads source pixels from memory and arranges them into
	source vectors suitable for the Arithmetic stage.

	Gather cost is often one of the largest contributors to
	total execution time.


Arithmetic

	Transforms source pixels into destination pixels.

	Arithmetic is typically implemented by a MathKernel.


MathKernel

	The core arithmetic operation of an algorithm.

	A MathKernel accepts one or more source vectors and
	produces one destination vector.

	In DoDelta-style algorithms the MathKernel typically:

		- Averages 4 source pixels.
		- Applies decay.
		- Produces destination pixels.


Store

	Writes destination pixels back to memory.


Tail

	Processes any remaining pixels that do not fit within
	the SIMD processing width.

	The Tail implementation should produce identical results
	to the baseline SIMD path.


Performance Concepts
--------------------


Pixel Throughput

	The number of destination pixels produced per iteration
	of an algorithm.

	Pixel Throughput is a convenient way to discuss and
	compare algorithm structures.

	Example:

		Produces 4 pixels per iteration.
		Produces 8 pixels per iteration.

	Higher Pixel Throughput does not necessarily imply
	better performance.


Algorithm Families
------------------


FourVector Algorithms
---------------------

	Algorithms which gather source pixels into four
	independent source vectors:

		p1
		p2
		p3
		p4

	FourVector Algorithms typically operate on each source
	pixel independently.

	FourVector Algorithms generally require three vector
	additions to produce the source-pixel sum.


Traditional Arithmetic

	A simple and straightforward FourVector approach.

	Each source pixel is gathered independently and
	processed independently.

	Traditional Arithmetic is commonly used as a baseline
	when evaluating alternative arithmetic strategies.

	Traditional Arithmetic is generally the simplest and
	easiest SIMD approach to understand, validate, and
	benchmark.

	Examples:

		BitCanvas16 Exp2 lineage.
		BitCanvas8 Exp100 lineage.
		BitCanvas32 Exp200 lineage.



TwoVector Algorithms
--------------------

PackedPair Algorithms

	Algorithms which reduce the four source vectors:

		p1
		p2
		p3
		p4

	into two source vectors:

		p1|p2
		p3|p4

	Adjacent source pixels are gathered as pairs during the
	Gather stage.

	Benefits typically include:

		- Fewer memory read operations.
		- Fewer source vectors.
		- Reduced Gather complexity.
		- Different Arithmetic opportunities.


PackedPair Gather

	Gather adjacent pixel pairs using a single memory read operation.

	Example:

		Read p1|p2 together.
		Read p3|p4 together.

	This reduces the source-vector count from four vectors
	to two vectors.


PackedPair Arithmetic

	Arithmetic which operates on source vectors organized by
	the PackedPair Gather strategy.

	Since adjacent source pixels already occupy neighboring
	lanes, some vector additions may be replaced by
	horizontal-add style operations.

	Example organization:

		p1|p2
		p3|p4

	BitCanvas8 Exp101 lineage currently uses this style of
	Arithmetic.



Specialized PackedPair Algorithms
---------------------------------


pseudo-SIMD Arithmetic

	My original scalar optimization used by:

		BitCanvas16::DoDelta_cpp_OPTIMIZED()
		BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63()

	Two 16-bit RGB565 pixels are packed into a single
	32-bit DWORD.

	Clever arithmetic and masking allow portions of
	two 16bit pixels to be manipulated simultaneously
	within a single 32bit scalar operation.

	Pseudo-SIMD arithmetic predates the use of SIMD
	instructions in BitCanvas16, but was inspired by
	learnings from MMX in BitCanvas32, and inspired
	the later PackedDomain algorithms.


PackedDomain Arithmetic

	Parallelized form of pseudo-SIMD.

	A specialization of PackedPair Arithmetic.

	Direct SIMD adaptation of my original
	pseudo-SIMD RGB565 DWORD algorithm.

	Preserves the original pseudo-SIMD
	arithmetic model while executing
	multiple copies simultaneously in
	32-bit SIMD lanes.

	Two RGB565 pixels are processed
	simultaneously inside each 32-bit lane
	using the same arithmetic approach as
	the original scalar DWORD implementation.

	Color channels are processed separately, but arithmetic
	is performed for two pixels simultaneously.


Adapted PackedDomain Arithmetic

	SIMD-native evolution of PackedDomain Arithmetic.

	A specialization of PackedPair Arithmetic.

	Retains the original PackedDomain
	algorithmic model while upgrading
	the scalar pseudo-SIMD sequences
	to simpler native SIMD operations.

	The underlying algorithm remains the same,
	but the arithmetic is promoted to full
	native SIMD operations, making the code
	simpler and easier to reason about.

	Example:

		BitCanvas16 Exp5d implementation.
		BitCanvas16 Exp7d implementation.
		BitCanvas16 Exp11 lineage.


Relationship Summary
--------------------

	FourVector Algorithms
		Traditional Arithmetic

	TwoVector Algorithms
		PackedPair Algorithms
			PackedPair Arithmetic
			PackedDomain Arithmetic
			Adapted PackedDomain Arithmetic

******************************************************************************/

// SIMD Experiment Lineage
//
// Exp100 = 8-pixel SSE2 Traditional Arithmetic investigation (widened 32-bit reference)
// Exp100a = 8-pixel SSE2 clever 16-bit decay formulation (APPROX without error correction)
// Exp100b = 8-pixel SSE2 clever 16-bit decay formulation (EXACT  with branchless error correction)
// Exp100c = 8-pixel SSE2 clever 16-bit decay formulation (EXACT Interleaved)
// Exp100d = 8-pixel SSE2 alternate clever 16-bit decay formulation (Multiply via _mm_mulhi_epu16, no need for correction)
// Exp100e = 8-pixel SSE2 alternate clever 16-bit decay formulation (Multiply via _mm_mulhi_epu16, Interleaved)
// Exp100f = 8-pixel SSE2 Traditional Arithmetic investigation (widened 32-bit lanes, SSE4.1 multiply: _mm_mullo_epi32)
// Exp101a = 8-pixel SSE2 PackedPair investigation
// Exp102a = 8-pixel SSSE3 PackedPair investigation (pseudo-horizontal-add: _mm_maddubs_epi16)
// Exp102b = 8-pixel SSE2 PackedPair investigation (_mm_mulhi_epu16)
// Exp103a = 16-pixel AVX2 Scalar Gather PackedPair
// Exp103b = 16-pixel AVX2 Vector Gather PackedPair (Mask + Shift + ADD)
// Exp103c = 16-pixel AVX2 Vector Gather PackedPair (Mask + Shift + ADD) Permutation Elimination
// Exp103d = 16-pixel AVX2 Vector Gather PackedPair (Mask + Shift + ADD) (Exp0_Human Scalar optimizations)
// Exp103e = 16-pixel AVX2 Vector Gather PackedPair (Mask + Shift + ADD) Permutation Elimination (Exp0_Human Scalar optimizations)
// Exp103f = 8-pixel AVX2 Vector Gather interleaved, and AVX2 Arithmetic (at 50% Utilization)
// Exp103g = 8-pixel AVX2 Vector Gather interleaved, and SSE2 Arithmetic (at 100% Utilization)
// Exp104a = 32-pixel AVX512 Vector Gather PackedPair
// Exp104b = 32-pixel AVX512 Vector Gather NO PERMUTE -> Arithmetic Bytewise PERMUTE to finalResult (Requires AVX-512VBMI)
// Exp104c = 16-pixel AVX512 Vector Gather + AVX2 Arithmetic
// Exp104d = 16-pixel AVX512 Vector Gather interleaved, and AVX512 Arithmetic (at 50% Utilization)
// Exp104e = 16-pixel AVX512 Vector Gather interleaved, and AVX2 Arithmetic (at 100% Utilization)
// _mm256_shuffle_epi8 -- byte lane shuffle
//_mm512_shuffle_epi8 -- byte lane shuffle
//_mm512_permutexvar_epi8 -- byte lane permutation(same or different cost ? ? ) // Requires AVX-512VBMI
//
//Shuffle is a simpler operation, therefore may be faster.
//
//What does `_mm512_shuffle_epi8` do ? Can rearrange any bytes * within * each of the four 128bit lanes.
//_mm512_permutexvar_epi8 allows full rearrangement.
//
// Skipped/Abandoned the Exp105 line (requires lower pixels per-iteration)
// Exp105a = 8-pixel AVX2 Gather+permute to 0x0A0B0C0D'0E0F0G0H, HADD (_mm_hadd_epi16)
// Exp105b = 16-pixel AVX2 Gather+permute to 0x0A0B0C0D'0E0F0G0H, HADD
//
// Exp 106 -- the Permutation Elimination investigation line
// Exp106a = 16-pixel AVX2 Vector Gather + two permutes, UNPACK hi/lo and HADD (one permute)
// Exp106b = 16-pixel AVX2 Vector Gather + zero permutes, UNPACK hi/lo and HADD (two permutes)
// Exp106c = 16-pixel AVX2 Vector Gather + zero permutes, UNPACK hi/lo and HADD (can we avoid the permutes? all but one)
// Exp106d = 16-pixel AVX2 Vector Gather + zero permutes, UNPACK hi/lo and HADD (one Store permute) (Exp0_Human Scalar optimizations)
//
// NOTE: The pixel number is always the OUTPUT or THROUGHPUT

/****************************************************************************

BitCanvas8::DoDelta SIMD Experiments and Benchmark Notes
=========================================================

Motivation
----------

The goal of these experiments is to determine whether SIMD can
outperform the existing scalar implementation:

		BitCanvas8::DoDelta_cpp_OPTIMIZED()

	while remaining bit-for-bit equivalent to the baseline algorithm.


Benchmark Results
-----------------

20,000 iteration benchmark:

Scalar reference implementations:

		CPP Baseline        ~ 8.1 - 9.1 sec
		CPP Optimized       ~ 5.7 - 6.1 sec

	SIMD experiments:

		SSE2   Exp100_Base   ~10.9 - 11.5 sec
		SSE41  Exp100f       ~10.9 - 11.3 sec
		SSE2   Exp100a_Apprx ~10.4 - 10.6 sec
		SSE2   Exp100b_Exact ~10.4 - 10.6 sec
		SSE2   Exp100d_Mult  ~10.3 - 10.6 sec
		SSE2   Exp100c_Inter ~10.2 - 10.7 sec
		SSE2   Exp100e_MulInt~10.1 - 10.4 sec
		SSSE3  Exp102a       ~ 5.5 -  6.0 sec
		SSE2   Exp101a       ~ 4.9 -  5.1 sec
		AVX2   Exp103a       ~ 4.7 -  5.0 sec
		SSE2   Exp102b       ~ 4.7 -  4.8 sec

SIMD + Gatherer Experiments:

		AVX2   Exp103f       ~ 3.1 -  3.2 sec
		AVX2   Exp103g       ~ 3.0 -  3.1 sec
		AVX512 Exp104c       ~ 3.0 -  3.1 sec
		AVX512 Exp104a       ~ 2.9 -  3.2 sec
		AVX512 Exp104b       ~ 2.9 -  3.2 sec
		AVX2   Exp103b       ~ 2.8 -  3.2 sec
		AVX2   Exp103c       ~ 2.8 -  3.0 sec
		AVX512 Exp104e       ~ 2.8 -  2.9 sec
		AVX2   Exp106a       ~ 2.7 -  3.2 sec
		AVX512 Exp104d       ~ 2.7 -  2.8 sec
		AVX2   Exp106b       ~ 2.7 -  3.0 sec
		AVX2   Exp106c       ~ 2.7 -  3.0 sec
		AVX2   Exp103e       ~ 2.7 -  2.8 sec
		AVX2   Exp103d       ~ 2.6 -  2.7 sec (2.9 sec once; often faster than Exp106d)
		AVX2   Exp106d       ~ 2.6 -  2.7 sec


Experiment Summary
------------------

[HISTORICAL EXPERIMENTS]

HistExp2000_BASELINE:

		Intentionally, naively reading/writing 8bit pixel values
		to provide a baseline to measure experiments against.

HistExp2000_D -- Trying a cheaper decay algorithm; unfinished.

		Motivation:
			Eliminate multiply and divide.


[MODERN EXPERIMENTS]

Exp100_BASELINE:
	SSE2 Traditional Arithmetic (reference)
	32-bit widened reference implementation to account for overflow errors when using 16bit math.

	Result:
		Validation successful.
		Slower than CPP_BASELINE.

	Observation:
		The obvious SIMD translation required
		32-bit widening due to DECAY8 overflow.

		An exact 16-bit reformulation was discovered
		that is correct for the entire valid domain
		after applying a small correction term.

Exp100a_Approximate:
	SSE2 Traditional Arithmetic;
	16-bit approximate decay formulation **NOT** using correction term.
	This experiment exists only for comparison to Exp100b to validate how expensive the correction code is to the algorithm.

	Result:
		Faster than Exp100_BASELINE.
		Much slower than the C++ algorithms

	Observation:
		No need to use this 16-bit decay approximation; correction cost appears negligible.

Exp100b_Exact:
	SSE2 Traditional Arithmetic; 16-bit exact decay formulation using **BRANCHLESS** correction term

	Result:
		Effectively identical to Exp100a (faster than Exp100_BASELINE; slower than C++ algorithms)
		The correction term appears effectively free.

	Observation:
		The DECAY8 operation caused an overflow, as it requires 17 bits of information to perform:

			int exact = (sum * 127) >> 9;

		We're working with 16bit lanes, but reformulate using only 16-bit arithmetic:

			uint16_t approx = ((sum << 6) - (sum >> 1)) >> 8;

		Initial approximation is exact for 1019 of
		1021 possible inputs.

		A small correction term restores exact
		equivalence over the entire valid domain:

			if (sum == 129 || sum == 641) --approx;

		Which can be simplified:

			if ((sum & 0x1FF) == 0x081) --approx;

Exp100c_Interleaved:
	SSE2 Traditional Arithmetic interleaved with the Gather vector steps, to see if reducing the live-time for the source vectors can reduce overall cost.

	Result:
		Comparable to Exp100b. Not a clear win. Compiler may already optimize.

	Observation:
		Explicit Gather/Arithmetic interleaving
		produced no clear benefit.

	Conclusion:
		Interleaving does not currently appear
		to justify the added complexity.

Exp100d_Multiply:
	SSE2 Traditional Arithmetic 16bit lanes, Multiply via _mm_mulhi_epu16, no need to widen to 32bit lanes, and no need for correction term

	Result:
		Slightly faster than Exp100b. Not a clear win.

Exp100e_MultiplyInterleaved:
	SSE2 Traditional Arithmetic interleaved with the Gather vector steps, to see if reducing the live-time for the source vectors can reduce overall cost.

	Result:
		Comparable to Exp100d_Multiply. Not a clear win. Compiler may already optimize.

Exp100f:
	SSE4.1 _mm_mullo_epi32() investigation.

	Replaced SSE2 32-bit multiply sequences
	with native SSE4.1 32-bit multiplication.

	Result:
		No meaningful improvement.

	Conclusion:
		The performance limitations of the
		Wide32 Traditional Arithmetic path
		do not appear to be caused primarily
		by the SSE2 multiply implementation.

Exp101a:
		SSE2 PackedPair Arithmetic; read adjacent pixel pairs together.
		Replaced the multiply by 127 with `(value << 8) - value` using _mm_slli_epi16 and _mm_sub_epi16

	Result:
		Faster than Exp100_BASELINE, Exp100a_Approximate, Exp100b_Exact,
		and cpp_OPTIMIZED.

	Observation:
		The original PackedPair optimization
		translates extremely well to SSE2.

Exp102a:
	IDEA: Use horizontal-add `_mm_hadd_epi16` but that doesn't work as it adds adjacent 16-bit lanes, and PackedPair is 8bit lanes.
	_mm_maddubs_epi16 is an alternative that requires SSSE3.

	Result:
		Slower than Exp101a.

Exp102b:
	PackedPair Arithmetic using _mm_mulhi_epu16() decay formulation (only SSE2)

		// floor(sum * 127 / 512), using the high 16 bits of the product.
		// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
		const __m128i decayScale = _mm_set1_epi16(0x3F80); // 16256 = 127 * 128
		const __m128i avg_decay = _mm_mulhi_epu16(sum, decayScale);

	Result:
		Faster than Exp101a.

	Observation:
		Hardware multiply outperformed the
		previous FastDecay8 formulation.

		Modern SIMD multiply appears cheaper
		than the additional instructions
		required to avoid multiplication.

Exp103a:
	AVX2 PackedPair Scalar Gather (AVX2 baseline).

	Doubles gather width and arithmetic width.

	Result:
		Comparable to Exp102b.

	Conclusion:
		Simply increasing SIMD width does not
		materially reduce total execution time.

		Remaining cost appears dominated by
		scalar transition-table address generation
		and source-pixel retrieval.

Exp103b:
	AVX2 PackedPair Vector Gather

	Goal:
		Replace scalar PackedPair source-pixel loads
		with AVX2 vector gather instructions.

	Approach:
		Use _mm256_i32gather_epi32() to gather source
		pixel pairs from the read buffer.

		Narrow gathered DWORD values to WORDs using:

			_mm256_packus_epi32()

	Results:
		Exp103a (AVX2 Scalar Gather)  ~5.0 sec
		Exp103b (AVX2 Vector Gather)  ~2.8 sec

		Approximate improvement:
			5.0 / 2.8 = 1.79x faster

	Conclusions:
		Major win.

		AVX2 Gather provides approximately 1.8x
		improvement over the scalar Gather approach.

		Gather optimization has a much larger impact
		than widening Arithmetic alone.

Exp103c:
	Permutation Elimination -- Apply the Exp106c
	permutation reduction technique to Exp103b,
	to remove two Gather-stage permutes.

	Result:
		Performance remained comparable to Exp103b.

Exp103d:
	Backport the BitCanvas32 scalar-side
	optimizations to Exp103b:
		- cache member variables in
		  local variables
		- direct pointer iteration
		- do/while loop structure

	Result:
		Consistently outperformed
		Exp103b.

Exp103e:
	Backport the BitCanvas32 scalar-side
	optimizations to Exp103c:
		- cache member variables in
		  local variables
		- direct pointer iteration
		- do/while loop structure

	Result:
		Consistently outperformed
		Exp103c.

		Observed improvements were
		comparable to Exp103d.

Exp103f:
	Interleaved Gather experiment.

	Replace separate top/bottom AVX2
	Vector Gather operations with a
	single interleaved Gather layout.

	Retain:
		- AVX2 Vector Gather
		- AVX2 Arithmetic

	Result:
		Consistently slower than
		Exp103d and Exp103e.

		Suggests the interleaved Gather
		layout introduces sufficient
		bookkeeping overhead to outweigh
		any reduction in Gather-stage
		permutation.

Exp103g:
	Interleaved Gather experiment.

	Follow-up to Exp103f.

	Retain the interleaved AVX2 Gather
	layout while reducing Arithmetic
	width from AVX2 to SSE2.

	Motivation:
		Determine whether narrower
		Arithmetic can offset the
		overhead introduced by the
		interleaved Gather layout.

	Result:
		Faster than Exp103f.

		Remained consistently slower than
		Exp103d and Exp103e.

		Suggests Arithmetic width is not
		the primary cause of Exp103f's
		regression.

Exp104a:
	AVX512 Vector Gather PackedPair

	Result:
		Slightly slower than Exp103b.

Exp104b: -- ARCHIVED
	AVX512 one Arithmetic Bytewise-Permute, replacing PACKUS and Gather Permute(s)

	Goal:
		Investigate whether AVX512 byte-level permutation
		can replace the existing output reordering
		sequence.

	Result:
		Slightly slower than Exp103b.

		No measurable performance improvement was
		observed relative to Exp104a.

		AVX512 implementations remain performance-
		competitive with AVX2 but do not outperform
		the current AVX2 leaders.

Exp104d:
	Interleaved Gather experiment.

	Replace separate top/bottom AVX512
	Vector Gather operations with an
	interleaved Gather layout.

	Retain:
		- AVX512 Vector Gather
		- AVX512 Arithmetic

	Result:
		Performed slightly better than the
		earlier AVX512 Gather variants.

		Remained competitive with Exp104a.

		Unlike the AVX2 implementations,
		the interleaved Gather layout did
		not incur a substantial penalty.

Exp104e:
	Interleaved Gather experiment.

	Follow-up to Exp104d.

	Use interleaved AVX512 Vector
	Collect data with AVX512 Gather and
	process it using AVX2 Arithmetic.

	Motivation:
		Determine whether narrower
		Arithmetic provides an advantage
		when using the interleaved AVX512
		Gather layout.

	Result:
		Comparable to Exp104d.

		Consistently faster than Exp104c.

		Suggests the Gather layout is more
		significant than Arithmetic width
		for this family of experiments.

Exp105a: -- SKIPPED/ABANDONED
	AVX2 Vector Gather PackedPair - HADD

	Result:
		Abandoned this line, because we investigated
		horizontal add in another experiment, which
		didn't require reordering the gathered pixels,
		therefore this experiment would incur more runtime
		cost, and necessarily lower pixel throughput
		per-iteration, therefore less interesting to pursue.

Exp106a:
	AVX2 Unpacked Arithmetic

	Goal:
		Replace PackedPair mask/shift arithmetic in Exp103b with
		an unpack and horizontal-add formulation.

	Result:
		Exp103b ~2.8-3.1 sec
		Exp106a ~2.7-2.9 sec
		Maybe slightly faster than Exp103b.

		Performs roughly the same amount of work:
			Exp103b:
				2 shifts
				2 masks
				3 adds
			Exp106a:
				4 unpacks
				2 adds
				1 hadd

Exp106b:
	AVX2 Unpacked Arithmetic -- reduce the number of required permute operations

	Goal:
		Determine whether PackedPair permutations can
		be postponed or eliminated.

	Background:
		Exp103b and Exp106a both perform the same
		lane permutation during Gather and again at
		the end of the Arithmetic stage.

		Much of the Arithmetic pipeline operates
		correctly regardless of lane ordering.

	Result:
		Slightly faster than Exp106a.
		Successfully traded 2 permute operations for 1 permute operation.

Exp106c:
	AVX2 Unpacked Arithmetic -- reduce the number of required permute operations

	Goal:
		Determine whether PackedPair permutations can
		be postponed or eliminated.

		Exp106a:
			Replace mask/shift arithmetic with
			unpack + horizontal-add arithmetic.

		Exp106b:
			Demonstrate that Gather-stage permutations
			can be deferred.

		Exp106c:
			Demonstrate that Gather-stage permutations
			can be eliminated entirely by replacing the
			final pack/permute sequence with a single
			permutevar operation.

	Result:
		Performance remained comparable to Exp106a and Exp106b.
		Reduced permutation count.

		The same technique could be applied to Exp103b.

Exp106d:
	Backport the BitCanvas32 scalar-side
	optimizations to Exp106c:
		- cache member variables in
		  local variables
		- direct pointer iteration
		- do/while loop structure

	Result:
		Consistently outperformed
		Exp106c.

		Observed improvements were
		comparable to Exp103d and
		Exp103e.

		Establishes that the BitCanvas32
		scalar-side optimizations are
		broadly beneficial across the
		BitCanvas8 experiment families.


Key Findings
------------

  - Exp100 arithmetic is not the primary bottleneck.

  - Assembly review shows the SIMD arithmetic is
	relatively compact, while source-vector
	construction requires large numbers of scalar
	loads and PINSRW instructions.

  - Gather construction appears expensive.

  - The original PackedPair optimization
	translates extremely well to SSE2.

  - Arithmetic-only benchmarking indicates that
	the Exp101a PackedPair arithmetic kernel
	is substantially faster than the Exp100
	Traditional Arithmetic kernel.

	Therefore, Exp101a's performance advantage
	cannot be attributed solely to gather
	construction improvements.

  - Arithmetic-only benchmarking shows that
	PackedPair Arithmetic is faster than
	Traditional Arithmetic.

  - The full-algorithm performance difference
	is larger than the arithmetic-only difference,
	suggesting gather construction also contributes
	significantly to overall performance.

BitCanvas16 Traditional: Reads in 8 pixels 4 times, so 32 pixels. Writes 8 pixels.
BitCanvas16 PackedDomain: Reads in 8 pixels 2 times, so 16 pixels. Writes 4 pixels.
BitCanvas8 Traditional: Reads in 8 pixels 4 times, so 32 pixels. Writes 8 pixels.
BitCanvas8 PackedPair: Reads in 16 pixels 2 times, so 32 pixels. Writes 8 pixels.

BitCanvas16 Traditional is the **ONLY** one of the four that utilizes the FULL width of the register for writes, so "maximum" potential throughput. This may be part of the reason it's faster than BitCanvas16 PackedDomain. Since both BitCanvas8 algorithms utilize half the register width, that could be part of the reason for the discrepancy.

"BitCanvas8 Traditional is not a perfect analog of: BitCanvas16 Traditional" Yes, but it occurs to me that CHANNELED color (16bit and 32bit) have natural gaps to provide the space to widen merely by masking away other color channels.

8bit is dense, as in there are no channels to mask away. It's fundamentally different, so there is no real analog. Either we Gather the data in a dense form and then recessarily WIDEN before performing math, or Gather the data in a wide format that does not utilize the full width.

HOWEVER, "utilizes the FULL width of the register" is not the best measure, because:
BitCanvas16 Dense Gather == BitCanvas16 Arithmetic representation
BitCanvas8 Dense Gather != BitCanvas8 Arithmetic representation

For BitCanvas8, 16bit lanes IS the most dense Arithmetic width we can use.
A denser Gather necessarily means you must transform the data before useful arithmetic can occur.


------------------------------------------------------------------------------
Performance Floor (a.k.a. what is the lowest bound for speed of 8bit mode vs 16bit mode?):
------------------------------------------------------------------------------

	Ideal BitCanvas8 would be ~50% of BitCanvas16, reading half the data.

		Given that GATHER costs dominate, then we can approximate the fastest
		we could make BitCanvas8 relative to BitCanvas16 is probably around 50%.

	Actual BitCanvas8:
		>50%

		because of gather overhead w.r.t. discarded data.

		AVX Gather must fetch 32-bit values.

		BitCanvas8 PackedPair consumes only 16 bits of each value.

		Therefore BitCanvas8 inherently discards
		approximately half of gathered data.

		This places a lower bound on achievable
		efficiency relative to BitCanvas16.

		AVX Vector Gather **IS** faster than Scalar Gather,
		therefore it's worth the extra overhead, because
		it's still lower than the alternative gather strategy.
		However, the higher bit depths don't have this extra overhead,
		so 8-bit may never be able to outperform (relative) to the expected performance floor.

	Current best:
		2.8 sec versus 3.8 sec, which means BitCanvas8's best is currently ~73.68% of BitCanvas16's best.

	We may be approaching the practical limit of this strategy, which is probably significantly higher than 50%.


Current Assessment
------------------

Exp102b:
	- Best pure-SSE2 implementation.

Exp106d:
	- Current AVX2 front-runner.
	- Best AVX Gather.
	- Best overall implementation across all instruction sets.


Future Investigation
--------------------

Open / Driving Questions:
-------------------------
- Does FastDecay matter beyond overflow avoidance?
  o Current evidence: No. It's purely for correctness. FastDecay8 is not an optimization; it's slower than the Multiply.
- Can Traditional ever catch PackedPair? (may not pay off until AVX2)
  o Current evidence: No.
  o Can we craft a 16bit Traditional Algorithm that is faster than PackedPair?
  o Can we craft an 8bit Traditional Algorithm that is less than 2x the cost of PackedPair?
- Can Dense Gather become viable?
  o Deferred until a compelling AVX-era hypothesis exists.
- Why does AVX-512 fail to outperform AVX2?
  o OPEN

MathKernel/Arithmetic Experiments:
----------------------------------
- Traditional Arithmetic (32bit lanes vs 16bit lanes)
  o DONE: Exp100b is faster than Exp100
  o Wide32bit Arithmetic -- obsoleted with _mm_mulhi_epu16; No longer need 32bits for correctness, and no longer need a correction term.
- Compare Exp100b and Exp101a math benchmark (is Traditional or PackedPair Arithmetic faster?)
  o DONE: Exp101a is faster (Expectation: PackedPair will win all tiers _unless_ we can produce a faster Traditional MathKernel)
- FastDecay8 vs Multiply (Traditional 32-bit)
  o DONE: Multiply is faster than FastDecay8.
  o These can inform the later dense experiments so we don't have to compare FastDecay8 vs Multiply going forward. Answer now which approach is faster, and we can likely eliminate the need to do the same for EVERY future experiment:
	- FastDecay8 vs Multiply (Traditional 32-bit lane Arithmetic) DONE
	- FastDecay8 vs Multiply (Traditional 16-bit lane Arithmetic) SKIPPED
	- FastDecay8 vs Multiply (PackedPair) SKIPPED
	- Consider revisiting after later investigations:
		Maybe FastDecay8 is slower in 32-bit Arithmetic,
		but faster in some special lower-register-pressure case.
  o FastDecay8 -- obsoleted with _mm_mulhi_epu16; No longer need 32bits for correctness, and no longer need a correction term.

- Verify that HORIZONTAL ADD is always after vector add, so we can reduce two vector adds to one horizontal add.
	o I'm pretty sure this is how I coded it, in all cases, but it's worth a quick check to make sure I didn't invert.

Full Algorithm Experiments:
--------------------------
- Gather/Arithmetic interleaving (Traditional 16bit Gather + 16bit lane Arithmetic)
	o Latgely uneventful. Maybe slightly better, but it could be noise, and the compiler could theoretically perform the same optimization.


SSSE3 Technology Tier investigations:
-------------------------------------
- horizontal-add PackedPair Arithmetic, reduce one addition


SSE4.1 investigations:
---------------
- Are there SSE2+ instructions that could improve the performance of BitCanvas8 Traditional Arithmetic?
	o YES: The obvious one is _mm_mullo_epi32() (SSE4.1), and it could help 32bit MathKernel implementations.
	o Would it matter? For the widened Exp100-style arithmetic: Possibly. For Exp100b: No. (unless we reintroduce multiply)
	o obsoleted with _mm_mulhi_epu16; pruned Wide32bit Arithmetic investigation tree.


Later Technology Tier investigations:
-------------------------------------
- AVX2 Gather
  o Consider Dense Gather investigations.
	-- DENSE Investigation Tree Postponed to AVX Gather
	- Traditional 8bit lane MathKernel (proof of concept, 8bit Gather)
	  o Compare widening vs masking approaches to be able to perform math in 16bit lanes.
	  o NOTE: Expect this experiment to fail miserably, due to increased register pressure, but it's worthwhile to rule out.
	  o However, it might still be interesting in the Interleaving set of experiments, if Interleaving can reduce register pressure to make this DENSE approach viable.
	- Traditional 8bit Gather+16bit Arithmetic (winner from above widening/masking experiment) vs `Traditional 16bit Gather + 16bit Arithmetic`
	  o want to answer if DENSE Arithmetic cost is less than 2x the cost of 16bit Arithmetic.
	- Gather/Arithmetic interleaving (Traditional 16bit Gather + 32bit lane Arithmetic)
	- Gather/Arithmetic interleaving (Traditional 8bit Gather + 16bit lane Arithmetic widened)
	- Gather/Arithmetic interleaving (Traditional 8bit Gather + 16bit lane Arithmetic masked)
	- Though I'll probably prune all the Dense Gather investigation, because BitCanvas8 Dense Gather != BitCanvas8 Arithmetic representation
		you must transform the data before useful arithmetic can occur.

AVX-512 investigations:
-----------------------

- Why doesn't AVX-512 outperform AVX2?
- Can we use one AVX-512 Gather, and then permute/cast to AVX2 width registers?

Deferred: -- Deprioritized / Backlog / Low Priority / Deferred / Postponed / Time-sinks / Shelved / Back burner / Downgraded / Reprioritized (too general):
---------
- Isolate Gather Cost
	o Compare Traditional 8bit lane Gather vs Traditional 16bit lane Gather
	o Compare the best Traditional Gather to PackedPair 16bit lane Gather.
- BitCanvas16 FastDecay investigations
	o Large project of experiments, across all tiers.
	o Postponed until after all the BitCanvas8 investigations.
	o BitCanvas8 investigations found no evidence that FastDecay8 is faster than multiply.
	o Future investigations should assume FastDecay8 is primarily a correctness technique unless proven otherwise.
- Wider store / batched write revisit (POSTPONED pending a reason to explore).
- Alternative exact DECAY8 formulations (Interesting, but likely a time-sink)
- Run a long-duration benchmark to resolve any remaining close races.
- Investigate SSSE3 PSHUFB-based gathers. "Design a PSHUFB gather prototype" Interesting, but Weak hypothesis. Probably DOA.
- Prototype a register-rotated gather????? DOA
	o Blur filters, interesting, and could make use of a register-rotated gather. (But this is an entirely different New Feature)
	o Edge detection, I could use SIMD for beat detection? It's not slow, but may be incorrect, so might be a bad choice for optimization.

 ****************************************************************************/


__forceinline __m128i Exp100_SSE2_TraditionalMathKernel_BAD_OVERFLOWS_16bitLanes(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	const __m128i decay = _mm_set1_epi16(127);

	__m128i sum = _mm_add_epi16(p1, p2);
	sum = _mm_add_epi16(sum, p3);
	sum = _mm_add_epi16(sum, p4);
	__m128i avg = _mm_mullo_epi16(sum, decay);
	avg = _mm_srli_epi16(avg, 9);

	return _mm_packus_epi16(avg, avg);
}

/*
* ((sum * 127) >> 9)); overflows the 16bit SIMD lanes
*
* This is absurdly close to being correct for all 1020 potential values.
* word_t result = ((sum << 6) - (sum >> 1)) >> 8;
*
* Why 1020? Well the maximum pixel value is 255.
* 4 * 255 == 1020, therefore we only need an operation that produces correct values for the range 0..1020
*
* There are only TWO values that are off by one and require subtracting 1 to get the correct value:
* 129 == 0x81 ==  0b000010000001
* 641 == 0x281 == 0b001010000001
*
* We can test for these two numbers via two equality checks, or a bitmask and one equality check.
*/
byte_t decay8_fast_exact(dword_t sum)
{
	dword_t result =
		((sum << 6) - (sum >> 1)) >> 8;

	if ((sum & 0x1FF) == 0x081)
		--result;

	return (byte_t)result;
}

__forceinline __m128i SSE2_decay8_fast_exact16(__m128i sum)
{
	// FastDecay8 (NOTE: this is correct for 1019/1021 values, so we need to apply a correction later)
	__m128i sum_l6 = _mm_slli_epi16(sum, 6);
	__m128i sum_r1 = _mm_srli_epi16(sum, 1);
	__m128i sum_decay = _mm_sub_epi16(sum_l6, sum_r1);
	__m128i avg_decay = _mm_srli_epi16(sum_decay, 8);

	// Apply a correction to fix up the 2 values that end up wrong using the FastDecay8 algorithm
	const __m128i mask9Bits = _mm_set1_epi16(0x01FF);
	const __m128i pattern = _mm_set1_epi16(0x0081);
	const __m128i one = _mm_set1_epi16(1);
	__m128i correctionMask = _mm_and_si128(sum, mask9Bits);
	correctionMask = _mm_cmpeq_epi16(correctionMask, pattern);
	correctionMask = _mm_and_si128(correctionMask, one);
	avg_decay = _mm_sub_epi16(avg_decay, correctionMask);

	return avg_decay;
}

__forceinline __m128i SSE2_decay8_fast_exact32(__m128i sum)
{
	// FastDecay8 (NOTE: this is correct for 1019/1021 values, so we need to apply a correction later)
	__m128i sum_l6 = _mm_slli_epi32(sum, 6);
	__m128i sum_r1 = _mm_srli_epi32(sum, 1);
	__m128i sum_decay = _mm_sub_epi32(sum_l6, sum_r1);
	__m128i avg_decay = _mm_srli_epi32(sum_decay, 8);

	// Apply a correction to fix up the 2 values that end up wrong using the FastDecay8 algorithm
	const __m128i mask9Bits = _mm_set1_epi32(0x01FF);
	const __m128i pattern = _mm_set1_epi32(0x0081);
	const __m128i one = _mm_set1_epi32(1);
	__m128i correctionMask = _mm_and_si128(sum, mask9Bits);
	correctionMask = _mm_cmpeq_epi32(correctionMask, pattern);
	correctionMask = _mm_and_si128(correctionMask, one);
	avg_decay = _mm_sub_epi32(avg_decay, correctionMask);

	return avg_decay;
}


// Traditional Arithmetic kernel.
//
// Average the four source pixels and apply DECAY8.
//
// Uses 32-bit widening to preserve exact behavior
// and serves as the correctness reference for the
// alternative 16-bit formulations.
__forceinline __m128i Exp100_SSE2_TraditionalMathKernel_BASELINE_Wide32(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	static const __m128i zero = _mm_setzero_si128();
	static const __m128i decay = _mm_set1_epi32(127);

	// Sum four source pixels.
	// Range:
	//     0 .. 1020
	//
	__m128i sum =
		_mm_add_epi16(
			_mm_add_epi16(p1, p2),
			_mm_add_epi16(p3, p4));

	// Expand:
	// 8x uint16 -> 8x uint32
	//
	__m128i sumLo = _mm_unpacklo_epi16(sum, zero);
	__m128i sumHi = _mm_unpackhi_epi16(sum, zero);

	// SSE2 only has _mm_mul_epu32(),
	// which multiplies lanes 0 and 2.
	//
	__m128i lo02 = _mm_mul_epu32(sumLo, decay);
	__m128i lo13 =
		_mm_mul_epu32(
			_mm_srli_si128(sumLo, 4),
			decay);

	__m128i hi02 = _mm_mul_epu32(sumHi, decay);
	__m128i hi13 =
		_mm_mul_epu32(
			_mm_srli_si128(sumHi, 4),
			decay);

	// Reassemble DWORD lanes.
	//
	__m128i prodLo =
		_mm_unpacklo_epi32(
			_mm_shuffle_epi32(lo02, _MM_SHUFFLE(0, 0, 2, 0)),
			_mm_shuffle_epi32(lo13, _MM_SHUFFLE(0, 0, 2, 0)));

	__m128i prodHi =
		_mm_unpacklo_epi32(
			_mm_shuffle_epi32(hi02, _MM_SHUFFLE(0, 0, 2, 0)),
			_mm_shuffle_epi32(hi13, _MM_SHUFFLE(0, 0, 2, 0)));

	// DECAY8
	//
	prodLo = _mm_srli_epi32(prodLo, 9);
	prodHi = _mm_srli_epi32(prodHi, 9);

	// 8x uint32 -> 8x uint16
	//
	__m128i packed16 = _mm_packs_epi32(prodLo, prodHi);

	// 8x uint16 -> 8x uint8
	//
	return _mm_packus_epi16(packed16, packed16);
}

__forceinline __m128i Exp100_SSE2_TraditionalMathKernel_BASELINE_Wide32_FastDecay8(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	static const __m128i zero = _mm_setzero_si128();
	static const __m128i decay = _mm_set1_epi32(127);

	// Sum four source pixels.
	// Range:
	//     0 .. 1020
	//
	__m128i sum =
		_mm_add_epi16(
			_mm_add_epi16(p1, p2),
			_mm_add_epi16(p3, p4));

	// Expand:
	// 8x uint16 -> 8x uint32
	//
	__m128i sumLo = _mm_unpacklo_epi16(sum, zero);
	__m128i sumHi = _mm_unpackhi_epi16(sum, zero);

	// FastDecay8
	__m128i lo02 = SSE2_decay8_fast_exact32(sumLo);
	__m128i lo13 = SSE2_decay8_fast_exact32(_mm_srli_si128(sumLo, 4));
	__m128i hi02 = SSE2_decay8_fast_exact32(sumHi);
	__m128i hi13 = SSE2_decay8_fast_exact32(_mm_srli_si128(sumHi, 4));

	// Reassemble DWORD lanes.
	//
	__m128i prodLo =
		_mm_unpacklo_epi32(
			_mm_shuffle_epi32(lo02, _MM_SHUFFLE(0, 0, 2, 0)),
			_mm_shuffle_epi32(lo13, _MM_SHUFFLE(0, 0, 2, 0)));

	__m128i prodHi =
		_mm_unpacklo_epi32(
			_mm_shuffle_epi32(hi02, _MM_SHUFFLE(0, 0, 2, 0)),
			_mm_shuffle_epi32(hi13, _MM_SHUFFLE(0, 0, 2, 0)));

	// 8x uint32 -> 8x uint16
	//
	__m128i packed16 = _mm_packs_epi32(prodLo, prodHi);

	// 8x uint16 -> 8x uint8
	//
	return _mm_packus_epi16(packed16, packed16);
}

// Better Multiply operation???? _mm_mullo_epi32
__forceinline __m128i Exp100f_SSE41_TraditionalMathKernel_Wide32Mullo(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	static const __m128i zero = _mm_setzero_si128();
	static const __m128i decay = _mm_set1_epi32(127);

	// Sum four source pixels.
	// Range:
	//     0 .. 1020
	//
	__m128i sum =
		_mm_add_epi16(
			_mm_add_epi16(p1, p2),
			_mm_add_epi16(p3, p4));

	// Expand:
	// 8x uint16 -> 8x uint32
	//
	__m128i sumLo = _mm_unpacklo_epi16(sum, zero);
	__m128i sumHi = _mm_unpackhi_epi16(sum, zero);

	__m128i prodLo = _mm_mullo_epi32(sumLo, decay);
	__m128i prodHi = _mm_mullo_epi32(sumHi, decay);

	// DECAY8
	//
	prodLo = _mm_srli_epi32(prodLo, 9);
	prodHi = _mm_srli_epi32(prodHi, 9);

	// 8x uint32 -> 8x uint16
	//
	__m128i packed16 = _mm_packs_epi32(prodLo, prodHi);

	// 8x uint16 -> 8x uint8
	//
	return _mm_packus_epi16(packed16, packed16);
}



// Traditional Arithmetic kernel. Approximation (1019/1021 correct)
//
// Average the four source pixels and apply DECAY8
// using a 16-bit reformulation that avoids widening.
//
// Produces the correct result for 1019 of 1021
// possible input sums.
__forceinline __m128i Exp100a_SSE2_TraditionalMathKernel_NoCorrection16(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	const __m128i decay = _mm_set1_epi16(127);

	__m128i sum = _mm_add_epi16(p1, p2);
	sum = _mm_add_epi16(sum, p3);
	sum = _mm_add_epi16(sum, p4);
	// FastDecay8 (NOTE: this is correct for 1019/1021 values)
	__m128i sum_l6 = _mm_slli_epi16(sum, 6);
	__m128i sum_r1 = _mm_srli_epi16(sum, 1);
	__m128i sum_decay = _mm_sub_epi16(sum_l6, sum_r1);
	__m128i avg_decay = _mm_srli_epi16(sum_decay, 8);

	return _mm_packus_epi16(avg_decay, avg_decay);
}

// Traditional Arithmetic kernel. Exact correction (1021/1021 correct)
//
// Average the four source pixels and apply DECAY8
// using an exact 16-bit reformulation.
//
// A small branchless correction restores exact
// equivalence with the widened reference kernel.
__forceinline __m128i Exp100b_SSE2_TraditionalMathKernel_WithCorrection16(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	const __m128i decay = _mm_set1_epi16(127);

	__m128i sum = _mm_add_epi16(p1, p2);
	sum = _mm_add_epi16(sum, p3);
	sum = _mm_add_epi16(sum, p4);
	__m128i avg_decay = SSE2_decay8_fast_exact16(sum);

	return _mm_packus_epi16(avg_decay, avg_decay);
}

// Traditional Arithmetic kernel. Alternative exact DECAY8 formulation
//
// Average the four source pixels and apply DECAY8
// using an alternative instruction _mm_mulhi_epu16
// which doesn't require a correction term
__forceinline __m128i Exp100d_SSE2_TraditionalMathKernel_Multiply16(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	const __m128i decay = _mm_set1_epi16(127);

	__m128i sum = _mm_add_epi16(p1, p2);
	sum = _mm_add_epi16(sum, p3);
	sum = _mm_add_epi16(sum, p4);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m128i decayScale = _mm_set1_epi16(0x3F80); // 16256 = 127 * 2^7
	const __m128i avg_decay = _mm_mulhi_epu16(sum, decayScale);

	return _mm_packus_epi16(avg_decay, avg_decay);
}

// Packed-domain arithmetic kernel.
//
// Operates directly on adjacent pixel pairs packed into
// 16-bit words, reducing arithmetic complexity and avoiding
// the widening required by the Traditional Arithmetic path.
__forceinline __m128i Exp101a_SSE2_PackedPairMathKernel(__m128i top, __m128i bottom)
{
	const __m128i lowMask = _mm_set1_epi16(0x00FF);
	const __m128i decay = _mm_set1_epi16(127);

	// p1 + p3
	__m128i low = _mm_add_epi16(
					_mm_and_si128(top, lowMask),
					_mm_and_si128(bottom, lowMask));

	// p2 + p4
	__m128i high = _mm_add_epi16(
					_mm_srli_epi16(top, 8),
					_mm_srli_epi16(bottom, 8));

	// p1+p2+p3+p4
	__m128i sum = _mm_add_epi16(low, high);

	// DECAY8
	// *127 >> 9
	//sum = _mm_mullo_epi16(sum, decay);
	//sum = _mm_srli_epi16(sum, 9);

	// FastDecay8 (NOTE: this is correct for 1019/1021 values, so we need to apply a correction later)
	__m128i sum_l6 = _mm_slli_epi16(sum, 6);
	__m128i sum_r1 = _mm_srli_epi16(sum, 1);
	__m128i sum_decay = _mm_sub_epi16(sum_l6, sum_r1);
	__m128i avg_decay = _mm_srli_epi16(sum_decay, 8);

	// Apply a correction to fix up the 2 values that end up wrong using the FastDecay8 algorithm
	const __m128i mask9Bits = _mm_set1_epi16(0x01FF);
	const __m128i pattern = _mm_set1_epi16(0x0081);
	const __m128i one = _mm_set1_epi16(1);
	__m128i correctionMask = _mm_and_si128(sum, mask9Bits);
	correctionMask = _mm_cmpeq_epi16(correctionMask, pattern);
	correctionMask = _mm_and_si128(correctionMask, one);
	avg_decay = _mm_sub_epi16(avg_decay, correctionMask);


	// 8 words -> 8 bytes
	return _mm_packus_epi16(avg_decay, avg_decay);
}

// Packed-domain arithmetic kernel.
//
// Operates directly on adjacent pixel pairs packed into
// 16-bit words, reducing arithmetic complexity and avoiding
// the widening required by the Traditional Arithmetic path.
//
// HORIZONTAL ADD
__forceinline __m128i Exp102a_SSSE3_PackedPairMathKernel(__m128i top, __m128i bottom)
{
	static const __m128i ones = _mm_set1_epi8(1);
	__m128i topPairs = _mm_maddubs_epi16(top, ones); // requires SSSE3
	__m128i bottomPairs = _mm_maddubs_epi16(bottom, ones); // requires SSSE3
	__m128i sum = _mm_add_epi16(topPairs, bottomPairs);
	__m128i avg_decay = SSE2_decay8_fast_exact16(sum);

	// 8 words -> 8 bytes
	return _mm_packus_epi16(avg_decay, avg_decay);
}

__forceinline __m128i Exp102b_SSE2_PackedPairMathKernel(__m128i top, __m128i bottom)
{
	const __m128i lowMask = _mm_set1_epi16(0x00FF);

	// p1 + p3
	const __m128i low = _mm_add_epi16(
		_mm_and_si128(top, lowMask),
		_mm_and_si128(bottom, lowMask));

	// p2 + p4
	const __m128i high = _mm_add_epi16(
		_mm_srli_epi16(top, 8),
		_mm_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m128i sum = _mm_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m128i decayScale = _mm_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m128i avg_decay = _mm_mulhi_epu16(sum, decayScale); // Free divide by 256

	// 8 words -> 8 bytes
	return _mm_packus_epi16(avg_decay, avg_decay);
}

__forceinline __m128i Exp103a_AVX2_PackedPairMathKernel(__m256i top, __m256i bottom)
{
	const __m256i lowMask = _mm256_set1_epi16(0x00FF);

	// p1 + p3
	const __m256i low = _mm256_add_epi16(
		_mm256_and_si256(top, lowMask),
		_mm256_and_si256(bottom, lowMask));

	// p2 + p4
	const __m256i high = _mm256_add_epi16(
		_mm256_srli_epi16(top, 8),
		_mm256_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m256i sum = _mm256_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// 16 words -> 16 bytes
	const __m256i result = _mm256_packus_epi16(avg_decay, avg_decay);

	// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
	//
	// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
	__m256i resultPermuted = _mm256_permute4x64_epi64(result, _MM_SHUFFLE(3, 1, 2, 0));
	__m128i finalPixels = _mm256_castsi256_si128(resultPermuted);
	return finalPixels;
}

__forceinline __m256i Exp103c_AVX2_PackedPairMathKernel(__m256i top, __m256i bottom)
{
	const __m256i lowMask = _mm256_set1_epi16(0x00FF);

	// p1 + p3
	const __m256i low = _mm256_add_epi16(
		_mm256_and_si256(top, lowMask),
		_mm256_and_si256(bottom, lowMask));

	// p2 + p4
	const __m256i high = _mm256_add_epi16(
		_mm256_srli_epi16(top, 8),
		_mm256_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m256i sum = _mm256_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// 16 words -> 16 bytes
	__m256i result = _mm256_packus_epi16(avg_decay, avg_decay);
	const __m256i index = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
	result = _mm256_permutevar8x32_epi32(result, index);
	return result;
}

__forceinline __m256i Exp104a_AVX512_PackedPairMathKernel(__m512i top, __m512i bottom)
{
	const __m512i lowMask = _mm512_set1_epi16(0x00FF);

	// p1 + p3
	const __m512i low = _mm512_add_epi16(
		_mm512_and_si512(top, lowMask),
		_mm512_and_si512(bottom, lowMask));

	// p2 + p4
	const __m512i high = _mm512_add_epi16(
		_mm512_srli_epi16(top, 8),
		_mm512_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m512i sum = _mm512_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m512i decayScale = _mm512_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m512i avg_decay = _mm512_mulhi_epu16(sum, decayScale);

	// 32 words -> 32 bytes
	const __m512i result = _mm512_packus_epi16(avg_decay, avg_decay);

	const __m512i permute = _mm512_set_epi64(7, 5, 3, 1, 6, 4, 2, 0);
	return _mm512_castsi512_si256(_mm512_permutexvar_epi64(permute, result));
}

// Measure whether ONE bytewise permute would be faster than PACKUS/PERMUTE64
// _mm512_permutexvar_epi8
// There is no AVX2 equivalent.
// - Measure whether ONE bytewise permute is faster than PACKUS/PERMUTE64.
__forceinline __m512i Exp104b_AVX512_PackedPairMathKernel(__m512i top, __m512i bottom)
{
	const __m512i lowMask = _mm512_set1_epi16(0x00FF);

	// p1 + p3
	const __m512i low = _mm512_add_epi16(
		_mm512_and_si512(top, lowMask),
		_mm512_and_si512(bottom, lowMask));

	// p2 + p4
	const __m512i high = _mm512_add_epi16(
		_mm512_srli_epi16(top, 8),
		_mm512_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m512i sum = _mm512_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m512i decayScale = _mm512_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m512i avg_decay = _mm512_mulhi_epu16(sum, decayScale);

	// 32 words -> 32 bytes
	__m512i result = avg_decay;
	__m512i indices = _mm512_set_epi8(
		0, 2, 4, 6,
		16, 18, 20, 22,
		32, 34, 36, 38,
		48, 50, 52, 54,
		8, 10, 12, 14,
		24, 26, 28, 30,
		40, 42, 44, 46,
		56, 58, 60, 62,

		62, 60, 58, 56,
		46, 44, 42, 40,
		30, 28, 26, 24,
		14, 12, 10, 8,
		54, 52, 50, 48,
		38, 36, 34, 32,
		22, 20, 18, 16,
		6, 4, 2, 0
		);

	result = _mm512_permutexvar_epi8(indices, result);
	return result;
}

// Input data should be arranged 0x0A0B0C0D'0E0F0G0H
// so it's already formatted in a way that HADD can use
// ABANDONED
__forceinline __m256i Exp105a_AVX2_WideHaddMathKernel(__m256i top, __m256i bottom)
{
	__m256i sum = _mm256_add_epi16(top, bottom);
	sum = _mm256_hadd_epi16(sum, sum);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// 16 words -> 16 bytes
	const __m256i result = _mm256_packus_epi16(avg_decay, avg_decay);

	// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
	//
	// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
	__m256i resultPermuted = _mm256_permute4x64_epi64(result, _MM_SHUFFLE(3, 1, 2, 0));
	return resultPermuted;
}

__forceinline __m256i Exp106a_AVX2_UnpackedMathKernel(__m256i top, __m256i bottom)
{
	const __m256i zero = _mm256_setzero_si256();

	__m256i lo_sum = _mm256_add_epi16(_mm256_unpacklo_epi8(top, zero), _mm256_unpacklo_epi8(bottom, zero));
	__m256i hi_sum = _mm256_add_epi16(_mm256_unpackhi_epi8(top, zero), _mm256_unpackhi_epi8(bottom, zero));
	__m256i sum = _mm256_hadd_epi16(lo_sum, hi_sum);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// 16 words -> 16 bytes
	const __m256i result = _mm256_packus_epi16(avg_decay, avg_decay);

	// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
	//
	// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
	__m256i resultPermuted = _mm256_permute4x64_epi64(result, _MM_SHUFFLE(3, 1, 2, 0));
	return resultPermuted;
}

// Slightly cheaper to move the two Gather permutes into a single permute in the Arithmetic
__forceinline __m256i Exp106b_AVX2_UnpackedMathKernel(__m256i top, __m256i bottom)
{
	const __m256i zero = _mm256_setzero_si256();
	// _mm_unpacklo_epi8

	__m256i lo_sum = _mm256_add_epi16(_mm256_unpacklo_epi8(top, zero), _mm256_unpacklo_epi8(bottom, zero));
	__m256i hi_sum = _mm256_add_epi16(_mm256_unpackhi_epi8(top, zero), _mm256_unpackhi_epi8(bottom, zero));
	__m256i sum = _mm256_hadd_epi16(lo_sum, hi_sum);

	// The gather results are missing their final 64-bit-chunk permutation.
	// Restore the expected sum order here instead.
	sum = _mm256_permute4x64_epi64(sum, _MM_SHUFFLE(3, 1, 2, 0));

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// 16 words -> 16 bytes
	const __m256i result = _mm256_packus_epi16(avg_decay, avg_decay);

	// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
	//
	// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
	__m256i resultPermuted = _mm256_permute4x64_epi64(result, _MM_SHUFFLE(3, 1, 2, 0));
	return resultPermuted;
}

// Slightly cheaper to move the two Gather permutes into a single permute in the Arithmetic
// Can also remove more, so we ONLY have one permute.
__forceinline __m256i Exp106c_AVX2_UnpackedMathKernel(__m256i top, __m256i bottom)
{
	const __m256i zero = _mm256_setzero_si256();

	__m256i lo_sum = _mm256_add_epi16(_mm256_unpacklo_epi8(top, zero), _mm256_unpacklo_epi8(bottom, zero));
	__m256i hi_sum = _mm256_add_epi16(_mm256_unpackhi_epi8(top, zero), _mm256_unpackhi_epi8(bottom, zero));
	__m256i sum = _mm256_hadd_epi16(lo_sum, hi_sum);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	__m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// How the original operations work:
	// result16 = {A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P}
	//
	// permute to {A, B, C, D, I, J, K, L, E, F, G, H, M, N, O, P}
	//
	// result8 = packed to {A, B, C, D, I, J, K, L, A, B, C, D, I, J, K, L, | E, F, G, H, M, N, O, P, E, F, G, H, M, N, O, P}
	//
	// permute to {A, B, C, D, I, J, K, L, E, F, G, H, M, N, O, P, | A, B, C, D, I, J, K, L, E, F, G, H, M, N, O, P}

	// result16 = {A, B, C, D, E, F, G, H, | I, J, K, L, M, N, O, P}
	//
	// result8 = packed to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H, | I, J, K, L, M, N, O, P, I, J, K, L, M, N, O, P}
	//
	// WHAT OPERATION to produce:
	// {A, B, C, D, I, J, K, L, E, F, G, H, M, N, O, P, | A, B, C, D, I, J, K, L, E, F, G, H, M, N, O, P}
	//
	// PERMUTE32!
	// 0, 4, 1, 5, 2, 6, 3, 7

	// 16 words -> 16 bytes
	__m256i result = _mm256_packus_epi16(avg_decay, avg_decay);
	const __m256i index = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
	result = _mm256_permutevar8x32_epi32(result, index);
	return result;
}

// Construct an 8-pixel SIMD source vector using scalar
// gathers and PINSRW.
//
// Used by the Traditional Arithmetic experiments.
__forceinline __m128i BitCanvas8::Exp100_SSE2_TraditionalGather128(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, const dword_t xOffset, const dword_t yOffset)
{
	const dword_t rowOffset = yOffset ? m_dwBufferWidth : 0;

	return _mm_set_epi16(
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 7] + rowOffset + xOffset],
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 6] + rowOffset + xOffset],
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 5] + rowOffset + xOffset],
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 4] + rowOffset + xOffset],
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 3] + rowOffset + xOffset],
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 2] + rowOffset + xOffset],
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 1] + rowOffset + xOffset],
		m_pReadBuffer8[lpTransitionTable[destPixelOffset + 0] + rowOffset + xOffset]);
}

// Gather 8 packed 16-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
__forceinline __m128i BitCanvas8::Exp101a_SSE2_PackedPairGather128(const PIXELMAP* lpTransitionTable, dword_t pixelOffset, dword_t rowOffset)
{
	const dword_t p0 = lpTransitionTable[pixelOffset + 0] + rowOffset;
	const dword_t p1 = lpTransitionTable[pixelOffset + 1] + rowOffset;
	const dword_t p2 = lpTransitionTable[pixelOffset + 2] + rowOffset;
	const dword_t p3 = lpTransitionTable[pixelOffset + 3] + rowOffset;
	const dword_t p4 = lpTransitionTable[pixelOffset + 4] + rowOffset;
	const dword_t p5 = lpTransitionTable[pixelOffset + 5] + rowOffset;
	const dword_t p6 = lpTransitionTable[pixelOffset + 6] + rowOffset;
	const dword_t p7 = lpTransitionTable[pixelOffset + 7] + rowOffset;

	return _mm_set_epi16(
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p7]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p6]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p5]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p4]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p3]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p2]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p1]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p0]));
}

// Gather 16 packed 16-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
__forceinline __m256i BitCanvas8::Exp103a_AVX2_PackedPairScalarGather256(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	const dword_t p0 = lpTransitionTable[destPixelOffset + 0] + rowOffset;
	const dword_t p1 = lpTransitionTable[destPixelOffset + 1] + rowOffset;
	const dword_t p2 = lpTransitionTable[destPixelOffset + 2] + rowOffset;
	const dword_t p3 = lpTransitionTable[destPixelOffset + 3] + rowOffset;
	const dword_t p4 = lpTransitionTable[destPixelOffset + 4] + rowOffset;
	const dword_t p5 = lpTransitionTable[destPixelOffset + 5] + rowOffset;
	const dword_t p6 = lpTransitionTable[destPixelOffset + 6] + rowOffset;
	const dword_t p7 = lpTransitionTable[destPixelOffset + 7] + rowOffset;
	const dword_t p8 = lpTransitionTable[destPixelOffset + 8] + rowOffset;
	const dword_t p9 = lpTransitionTable[destPixelOffset + 9] + rowOffset;
	const dword_t p10 = lpTransitionTable[destPixelOffset + 10] + rowOffset;
	const dword_t p11 = lpTransitionTable[destPixelOffset + 11] + rowOffset;
	const dword_t p12 = lpTransitionTable[destPixelOffset + 12] + rowOffset;
	const dword_t p13 = lpTransitionTable[destPixelOffset + 13] + rowOffset;
	const dword_t p14 = lpTransitionTable[destPixelOffset + 14] + rowOffset;
	const dword_t p15 = lpTransitionTable[destPixelOffset + 15] + rowOffset;

	return _mm256_set_epi16(
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p15]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p14]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p13]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p12]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p11]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p10]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p9]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p8]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p7]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p6]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p5]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p4]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p3]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p2]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p1]),
		*reinterpret_cast<const word_t*>(&m_pReadBuffer8[p0]));
}

// Gather 16 packed 16-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
__forceinline __m256i BitCanvas8::Exp103b_AVX2_PackedPairVectorGather256(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	//
	// Load 16 transition-table offsets.
	//
	__m256i byteOffsets0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(&lpTransitionTable[destPixelOffset]));
	__m256i byteOffsets1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(&lpTransitionTable[destPixelOffset + 8]));

	if (rowOffset)
	{
		const __m256i row = _mm256_set1_epi32(rowOffset);
		byteOffsets0 = _mm256_add_epi32(byteOffsets0, row);
		byteOffsets1 = _mm256_add_epi32(byteOffsets1, row);
	}

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(m_pReadBuffer8);
	__m256i gathered0 = _mm256_i32gather_epi32(readBuffer32, byteOffsets0, 1);
	__m256i gathered1 = _mm256_i32gather_epi32(readBuffer32, byteOffsets1, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	const __m256i low16Mask = _mm256_set1_epi32(0x0000FFFF);

	gathered0 = _mm256_and_si256(gathered0, low16Mask);
	gathered1 = _mm256_and_si256(gathered1, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   16 packed words
	//
	// suitable for Exp103a_AVX2_PackedPairMathKernel().
	//

	__m256i packedWords = _mm256_packus_epi32(gathered0, gathered1);

	//
	// Fix lane ordering.
	//
	// Convert:
	// 0 1 2 3 | 8 9 A B | 4 5 6 7 | C D E F
	//
	// into:
	// 0 1 2 3 | 4 5 6 7 | 8 9 A B | C D E F
	packedWords = _mm256_permute4x64_epi64(packedWords, _MM_SHUFFLE(3, 1, 2, 0));

	return packedWords;
}

// Gather 32 packed 16-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
__forceinline __m512i BitCanvas8::Exp104a_AVX512_PackedPairVectorGather512(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	//
	// Load 32 transition-table offsets.
	//
	__m512i byteOffsets0 = _mm512_load_si512(reinterpret_cast<const __m512i*>(&lpTransitionTable[destPixelOffset]));
	__m512i byteOffsets1 = _mm512_load_si512(reinterpret_cast<const __m512i*>(&lpTransitionTable[destPixelOffset + 16]));

	if (rowOffset)
	{
		const __m512i row = _mm512_set1_epi32(rowOffset);
		byteOffsets0 = _mm512_add_epi32(byteOffsets0, row);
		byteOffsets1 = _mm512_add_epi32(byteOffsets1, row);
	}

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(m_pReadBuffer8);
	__m512i gathered0 = _mm512_i32gather_epi32(byteOffsets0, readBuffer32, 1);
	__m512i gathered1 = _mm512_i32gather_epi32(byteOffsets1, readBuffer32, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	const __m512i low16Mask = _mm512_set1_epi32(0x0000FFFF);

	gathered0 = _mm512_and_si512(gathered0, low16Mask);
	gathered1 = _mm512_and_si512(gathered1, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   16 packed words
	//
	// suitable for Exp104a_AVX512_PackedPairMathKernel().
	//

	__m512i packedWords = _mm512_packus_epi32(gathered0, gathered1);

	//
	// Fix lane ordering.
	//
	const __m512i permute = _mm512_set_epi64(7, 5, 3, 1, 6, 4, 2, 0);
	packedWords = _mm512_permutexvar_epi64(permute, packedWords);

	return packedWords;
}

// Gather 32 packed 16-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
// NO PERMUTE
__forceinline __m512i BitCanvas8::Exp104b_AVX512_PackedPairVectorGather512(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	//
	// Load 32 transition-table offsets.
	//
	__m512i byteOffsets0 = _mm512_load_si512(reinterpret_cast<const __m512i*>(&lpTransitionTable[destPixelOffset]));
	__m512i byteOffsets1 = _mm512_load_si512(reinterpret_cast<const __m512i*>(&lpTransitionTable[destPixelOffset + 16]));

	if (rowOffset)
	{
		const __m512i row = _mm512_set1_epi32(rowOffset);
		byteOffsets0 = _mm512_add_epi32(byteOffsets0, row);
		byteOffsets1 = _mm512_add_epi32(byteOffsets1, row);
	}

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(m_pReadBuffer8);
	__m512i gathered0 = _mm512_i32gather_epi32(byteOffsets0, readBuffer32, 1);
	__m512i gathered1 = _mm512_i32gather_epi32(byteOffsets1, readBuffer32, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	const __m512i low16Mask = _mm512_set1_epi32(0x0000FFFF);

	gathered0 = _mm512_and_si512(gathered0, low16Mask);
	gathered1 = _mm512_and_si512(gathered1, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   16 packed words
	//
	// suitable for Exp104b_AVX512_PackedPairMathKernel().
	//

	__m512i packedWords = _mm512_packus_epi32(gathered0, gathered1);

	//
	// Fix lane ordering.
	//
	//const __m512i permute = _mm512_set_epi64(7, 5, 3, 1, 6, 4, 2, 0);
	//packedWords = _mm512_permutexvar_epi64(permute, packedWords);
	return packedWords;
}

// Gather 16 packed 16-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
// See if we can eliminate the permute here (and only pay it in Arithmetic)
__forceinline __m256i BitCanvas8::Exp106b_AVX2_PackedPairVectorGather256(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	//
	// Load 16 transition-table offsets.
	//
	__m256i byteOffsets0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(&lpTransitionTable[destPixelOffset]));
	__m256i byteOffsets1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(&lpTransitionTable[destPixelOffset + 8]));

	if (rowOffset)
	{
		const __m256i row = _mm256_set1_epi32(rowOffset);
		byteOffsets0 = _mm256_add_epi32(byteOffsets0, row);
		byteOffsets1 = _mm256_add_epi32(byteOffsets1, row);
	}

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(m_pReadBuffer8);
	__m256i gathered0 = _mm256_i32gather_epi32(readBuffer32, byteOffsets0, 1);
	__m256i gathered1 = _mm256_i32gather_epi32(readBuffer32, byteOffsets1, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	const __m256i low16Mask = _mm256_set1_epi32(0x0000FFFF);

	gathered0 = _mm256_and_si256(gathered0, low16Mask);
	gathered1 = _mm256_and_si256(gathered1, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   16 packed words
	//
	// suitable for Exp106b_AVX2_PackedPairMathKernel().
	//

	__m256i packedWords = _mm256_packus_epi32(gathered0, gathered1);
	return packedWords;
}

// Scalar cleanup path.
//
// Handles any remaining pixels after SIMD processing
// and matches the baseline implementation exactly.
__forceinline void BitCanvas8::Exp100_ScalarTail(const PIXELMAP* lpTransitionTable, dword_t pixelOffset)
{
	while (pixelOffset < m_dwBufferByteLength)
	{
		dword_t pixel = lpTransitionTable[pixelOffset];
		dword_t pixel3 = pixel + m_dwBufferWidth;

		dword_t p12 = *reinterpret_cast<const word_t*>(&m_pReadBuffer8[pixel]);
		dword_t p34 = *reinterpret_cast<const word_t*>(&m_pReadBuffer8[pixel3]);

		dword_t sum =
			(p12 & 0x00FF) +
			(p34 & 0x00FF) +
			((p12 & 0xFF00) >> 8) +
			((p34 & 0xFF00) >> 8);

		m_pWriteBuffer8[pixelOffset] =
			static_cast<byte_t>(
				(sum * 127) >> 9);

		++pixelOffset;
	}
}

// Straightforward implementation just to work out any issues writing the algorithm in SSE2.
// Requires widening to 32bit lanes to prevent overflowing the 16bit lanes.
// We really have 17bits of information we're working with, so it's a shame it doesn't fit neatly within 16bits,
// but that's why we're starting with a straightforward implementation, to work out issues like this!
void BitCanvas8::DoDelta_SSE2_experiment100_BASELINE(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i p1 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		const __m128i p3 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		const __m128i p4 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		const __m128i result = Exp100_SSE2_TraditionalMathKernel_BASELINE_Wide32(p1, p2, p3, p4);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Faster variant, arrives at the approximately correct value.
// Avoid widening the 16bit lanes using clever math to ensure no overflow/underflow.
// Unfortunately, there is a small error, as in we get the correct value for 1019/1021 values.
// This is likely "good enough" for a human watching the screen
void BitCanvas8::DoDelta_SSE2_experiment100a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i p1 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		const __m128i p3 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		const __m128i p4 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		const __m128i result = Exp100a_SSE2_TraditionalMathKernel_NoCorrection16(p1, p2, p3, p4);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Faster variant, arrives at the EXACTLY correct value.
// Avoid widening the 16bit lanes using clever math to ensure no overflow/underflow.
// Unfortunately, we need a few extra instructions to fix up the value to ensure we produce EXACTLY the same values as the BASELINE/REFERENCE implementations.
// Now generates the correct output values for all possible 1021 input values.
// Fortunately, this performs virtually identically to Exp100a, so we get correction "for free"
void BitCanvas8::DoDelta_SSE2_experiment100b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i p1 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		const __m128i p3 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		const __m128i p4 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		const __m128i result = Exp100b_SSE2_TraditionalMathKernel_WithCorrection16(p1, p2, p3, p4);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

//Traditional 16bit Gather
//+
//Traditional 16bit Arithmetic
//+
//Interleaving
void BitCanvas8::DoDelta_SSE2_experiment100c(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i p1 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		//const __m128i result = Exp100b_SSE2_TraditionalMathKernel_WithCorrection16(p1, p2, p3, p4);

		const __m128i decay = _mm_set1_epi16(127);

		__m128i sum = _mm_add_epi16(p1, p2);
		const __m128i p3 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		sum = _mm_add_epi16(sum, p3);
		const __m128i p4 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		sum = _mm_add_epi16(sum, p4);
		__m128i avg_decay = SSE2_decay8_fast_exact16(sum);

		const __m128i result = _mm_packus_epi16(avg_decay, avg_decay);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Alternative exact DECAY8 formulation.
// Faster variant, arrives at the EXACTLY correct value.
// Avoid widening the 16bit lanes using clever math to ensure no overflow/underflow.
// Fortunately, we can use a single instruction to multiply and take the upper byte.
// No need for "correction" anymore.
void BitCanvas8::DoDelta_SSE2_experiment100d(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i p1 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		const __m128i p3 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		const __m128i p4 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		const __m128i result = Exp100d_SSE2_TraditionalMathKernel_Multiply16(p1, p2, p3, p4);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Alternative exact DECAY8 formulation. Interleaved Gather and Arithmetic.
// Faster variant, arrives at the EXACTLY correct value.
// Avoid widening the 16bit lanes using clever math to ensure no overflow/underflow.
// Fortunately, we can use a single instruction to multiply and take the upper byte.
// No need for "correction" anymore.
void BitCanvas8::DoDelta_SSE2_experiment100e(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i p1 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		//const __m128i result = Exp100d_SSE2_TraditionalMathKernel_Multiply16(p1, p2, p3, p4);

		const __m128i decay = _mm_set1_epi16(127);

		__m128i sum = _mm_add_epi16(p1, p2);
		const __m128i p3 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		sum = _mm_add_epi16(sum, p3);
		const __m128i p4 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		sum = _mm_add_epi16(sum, p4);

		// floor(sum * 127 / 512), using the high 16 bits of the product.
		// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
		const __m128i decayScale = _mm_set1_epi16(0x3F80); // 16256 = 127 * 128
		const __m128i avg_decay = _mm_mulhi_epu16(sum, decayScale); // Free divide by 256

		const __m128i result = _mm_packus_epi16(avg_decay, avg_decay);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Faster variant, arrives at the EXACTLY correct value.
// Avoid widening the 16bit lanes using clever math to ensure no overflow/underflow.
// Fortunately, we can use a single instruction to multiply and take the upper byte.
// No need for "correction" anymore.
void BitCanvas8::DoDelta_SSE41_experiment100f(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i p1 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		const __m128i p3 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		const __m128i p4 = Exp100_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		const __m128i result = Exp100f_SSE41_TraditionalMathKernel_Wide32Mullo(p1, p2, p3, p4);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Packed-Domain Arithmetic kernel.
//
// Operates on pairs of adjacent pixels packed into
// 16-bit words, reducing arithmetic complexity while
// preserving exact output values.
void BitCanvas8::DoDelta_SSE2_experiment101a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i top = Exp101a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp101a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp101a_SSE2_PackedPairMathKernel(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas8::DoDelta_SSSE3_experiment102a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i top = Exp101a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp101a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp102a_SSSE3_PackedPairMathKernel(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas8::DoDelta_SSE2_experiment102b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 BYTE lanes
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		const __m128i top = Exp101a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp101a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp102b_SSE2_PackedPairMathKernel(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// AVX2 Baseline, regular gather, wider MathKernel
void BitCanvas8::DoDelta_AVX2_experiment103a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 BYTE lanes
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		const __m256i top = Exp103a_AVX2_PackedPairScalarGather256(lpTransitionTable, destPixelOffset, 0);
		const __m256i bottom = Exp103a_AVX2_PackedPairScalarGather256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp103a_AVX2_PackedPairMathKernel(top, bottom);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// AVX2 Gather, wider MathKernel
void BitCanvas8::DoDelta_AVX2_experiment103b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 BYTE lanes
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		const __m256i top = Exp103b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, 0);
		const __m256i bottom = Exp103b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp103a_AVX2_PackedPairMathKernel(top, bottom);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// AVX2 Gather, wider MathKernel Apply learning from Exp106c
void BitCanvas8::DoDelta_AVX2_experiment103c(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 BYTE lanes
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		const __m256i top = Exp106b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, 0);
		const __m256i bottom = Exp106b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i result = Exp103c_AVX2_PackedPairMathKernel(top, bottom);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			_mm256_castsi256_si128(result));

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Gather 16 packed 16-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
__forceinline __m256i Exp103d_AVX2_PackedPairVectorGather256(const byte_t* readBase, const PIXELMAP* lpTransitionTable, dword_t rowOffset)
{
	//
	// Load 16 transition-table offsets.
	//
	__m256i byteOffsets0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(lpTransitionTable));
	__m256i byteOffsets1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(&lpTransitionTable[8]));

	if (rowOffset)
	{
		const __m256i row = _mm256_set1_epi32(rowOffset);
		byteOffsets0 = _mm256_add_epi32(byteOffsets0, row);
		byteOffsets1 = _mm256_add_epi32(byteOffsets1, row);
	}

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(readBase);
	__m256i gathered0 = _mm256_i32gather_epi32(readBuffer32, byteOffsets0, 1);
	__m256i gathered1 = _mm256_i32gather_epi32(readBuffer32, byteOffsets1, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	// WAIT Do we need to mask this?
	const __m256i low16Mask = _mm256_set1_epi32(0x0000FFFF);

	gathered0 = _mm256_and_si256(gathered0, low16Mask);
	gathered1 = _mm256_and_si256(gathered1, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   16 packed words
	//
	// suitable for Exp103a_AVX2_PackedPairMathKernel().
	//

	__m256i packedWords = _mm256_packus_epi32(gathered0, gathered1);

	//
	// Fix lane ordering.
	//
	// Convert:
	// 0 1 2 3 | 8 9 A B | 4 5 6 7 | C D E F
	//
	// into:
	// 0 1 2 3 | 4 5 6 7 | 8 9 A B | C D E F
	packedWords = _mm256_permute4x64_epi64(packedWords, _MM_SHUFFLE(3, 1, 2, 0));

	return packedWords;
}

__forceinline __m256i Exp103e_AVX2_PackedPairVectorGather256(const byte_t* readBase, const PIXELMAP* lpTransitionTable, dword_t rowOffset)
{
	//
	// Load 16 transition-table offsets.
	//
	__m256i byteOffsets0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(lpTransitionTable));
	__m256i byteOffsets1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(&lpTransitionTable[8]));

	if (rowOffset)
	{
		const __m256i row = _mm256_set1_epi32(rowOffset);
		byteOffsets0 = _mm256_add_epi32(byteOffsets0, row);
		byteOffsets1 = _mm256_add_epi32(byteOffsets1, row);
	}

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(readBase);
	__m256i gathered0 = _mm256_i32gather_epi32(readBuffer32, byteOffsets0, 1);
	__m256i gathered1 = _mm256_i32gather_epi32(readBuffer32, byteOffsets1, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	// WAIT Do we need to mask this?
	const __m256i low16Mask = _mm256_set1_epi32(0x0000FFFF);

	gathered0 = _mm256_and_si256(gathered0, low16Mask);
	gathered1 = _mm256_and_si256(gathered1, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   16 packed words
	//
	// suitable for Exp103a_AVX2_PackedPairMathKernel().
	//

	__m256i packedWords = _mm256_packus_epi32(gathered0, gathered1);
	return packedWords;
}

void BitCanvas8::DoDelta_AVX2_experiment103d(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 16);

	//
	// Process 16 BYTE lanes
	//
	do
	{
		const __m256i top = Exp103d_AVX2_PackedPairVectorGather256(readBase, pTransition, 0);
		const __m256i bottom = Exp103d_AVX2_PackedPairVectorGather256(readBase, pTransition, widthPixels);
		pTransition += 16;
		const __m128i result = Exp103a_AVX2_PackedPairMathKernel(top, bottom);

		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), result);

		pWrite += 16;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 16));
}

void BitCanvas8::DoDelta_AVX2_experiment103e(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 16);

	//
	// Process 16 BYTE lanes
	//
	do
	{
		const __m256i top = Exp103e_AVX2_PackedPairVectorGather256(readBase, pTransition, 0);
		const __m256i bottom = Exp103e_AVX2_PackedPairVectorGather256(readBase, pTransition, widthPixels);
		pTransition += 16;
		const __m256i result = Exp103c_AVX2_PackedPairMathKernel(top, bottom);

		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(result));

		pWrite += 16;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 16));
}

__forceinline __m256i Exp103f_AVX2_PackedPairVectorGather256(const byte_t* readBase, const PIXELMAP* lpTransitionTable, dword_t rowOffset)
{
	//
	// Load 4 transition-table offsets.
	//
	__m256i pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(lpTransitionTable)));

	const __m256i permuteIndicesTT = _mm256_setr_epi32(0, 1, 2, 3, 0, 1, 2, 3);
	const __m256i pixel13Indices32 = _mm256_permutexvar_epi32(permuteIndicesTT, pixel1Indices32);
	const __m256i gatherIndices0 = _mm256_add_epi32(pixel13Indices32, _mm256_set_epi32(rowOffset, rowOffset, rowOffset, rowOffset, 0, 0, 0, 0));

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(readBase);
	__m256i gathered0 = _mm256_i32gather_epi32(readBuffer32, gatherIndices0, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	const __m256i low16Mask = _mm256_set1_epi32(0x0000FFFF);

	gathered0 = _mm256_and_si256(gathered0, low16Mask);


	//
	// Load 8 transition-table offsets.
	//
	pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(&lpTransitionTable[4])));

	const __m256i pixel13Indices32_1 = _mm256_permutexvar_epi32(permuteIndicesTT, pixel1Indices32);
	const __m256i gatherIndices1 = _mm256_add_epi32(pixel13Indices32_1, _mm256_set_epi32(rowOffset, rowOffset, rowOffset, rowOffset, 0, 0, 0, 0));

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	__m256i gathered1 = _mm256_i32gather_epi32(readBuffer32, gatherIndices1, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	gathered1 = _mm256_and_si256(gathered1, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   8 packed words
	//
	// suitable for Exp103f_AVX2_PackedPairMathKernel() and
	// Exp103g_AVX2nSSE2_PackedPairMathKernel().
	//

	__m256i packedWords = _mm256_packus_epi32(gathered0, gathered1);

	return packedWords;
}

__forceinline __m128i Exp103f_AVX2_PackedPairMathKernel(__m256i input)
{
	const __m256i lowMask = _mm256_set1_epi16(0x00FF);

	__m256i top = _mm256_zextsi128_si256(_mm256_extracti128_si256(input, 1));
	__m256i bottom = _mm256_zextsi128_si256(_mm256_castsi256_si128(input));

	// p1 + p3
	const __m256i low = _mm256_add_epi16(
		_mm256_and_si256(top, lowMask),
		_mm256_and_si256(bottom, lowMask));

	// p2 + p4
	const __m256i high = _mm256_add_epi16(
		_mm256_srli_epi16(top, 8),
		_mm256_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m256i sum = _mm256_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// 32 words -> 32 bytes
	const __m256i result = _mm256_packus_epi16(avg_decay, avg_decay);

	const __m256i permute = _mm256_set_epi64x(3, 1, 2, 0);
	return _mm256_castsi256_si128(_mm256_permutexvar_epi64(permute, result));
}

__forceinline __m128i Exp103g_AVX2nSSE2_PackedPairMathKernel(__m256i input)
{
	const __m128i lowMask = _mm_set1_epi16(0x00FF);

	__m128i top = _mm256_extracti128_si256(input, 1);
	__m128i bottom = _mm256_castsi256_si128(input);

	// p1 + p3
	const __m128i low = _mm_add_epi16(
		_mm_and_si128(top, lowMask),
		_mm_and_si128(bottom, lowMask));

	// p2 + p4
	const __m128i high = _mm_add_epi16(
		_mm_srli_epi16(top, 8),
		_mm_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m128i sum = _mm_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m128i decayScale = _mm_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m128i avg_decay = _mm_mulhi_epu16(sum, decayScale);

	// 32 words -> 32 bytes
	const __m128i result = _mm_packus_epi16(avg_decay, avg_decay);

	return result;
}

// Exp103f: Use AVX2 Gather interleaved, and AVX2 Arithmetic (at 50% Utilization)
//less TT processing
//less gather bookkeeping
//fewer gather streams
//
//Eliminate duplicated TT processing.
//
//Eliminate separate top/bottom gather
//streams.
//
//Potentially reduce register lifetime.
//
//Potentially reduce shuffle/pack
//bookkeeping.
//
//Exploit AVX2 permutes more directly.
void BitCanvas8::DoDelta_AVX2_experiment103f(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 8);

	//
	// Process eight 1-BYTE lanes
	//
	do
	{
		const __m256i input = Exp103f_AVX2_PackedPairVectorGather256(readBase, pTransition, widthPixels);
		pTransition += 8;
		const __m128i result = Exp103f_AVX2_PackedPairMathKernel(input);

		_mm_storel_epi64(reinterpret_cast<__m128i*>(pWrite), result);

		pWrite += 8;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 8));
}

// Exp103g: Use AVX2 Gather interleaved, and SSE2 Arithmetic (at 100% Utilization)
//less TT processing
//less gather bookkeeping
//fewer gather streams
//
//Eliminate duplicated TT processing.
//
//Eliminate separate top/bottom gather
//streams.
//
//Potentially reduce register lifetime.
//
//Potentially reduce shuffle/pack
//bookkeeping.
//
//Exploit AVX2 permutes more directly.
void BitCanvas8::DoDelta_AVX2_experiment103g(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 8);

	//
	// Process eight 1-BYTE lanes
	//
	do
	{
		const __m256i input = Exp103f_AVX2_PackedPairVectorGather256(readBase, pTransition, widthPixels);
		pTransition += 8;
		const __m128i result = Exp103g_AVX2nSSE2_PackedPairMathKernel(input);

		_mm_storel_epi64(reinterpret_cast<__m128i*>(pWrite), result);

		pWrite += 8;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 8));
}

// AVX512 Gather, wider MathKernel
void BitCanvas8::DoDelta_AVX512_experiment104a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 32 1-BYTE lanes
	//
	while (destPixelOffset + 31 < m_dwBufferLength)
	{
		const __m512i top = Exp104a_AVX512_PackedPairVectorGather512(lpTransitionTable, destPixelOffset, 0);
		const __m512i bottom = Exp104a_AVX512_PackedPairVectorGather512(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i result = Exp104a_AVX512_PackedPairMathKernel(top, bottom);

		_mm256_store_si256(
			reinterpret_cast<__m256i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 32;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Eliminate permute in Gather stage
//
// This still lost to Exp103c/Exp106c, therefore I'm shelving the AVX512 investigation for now
void BitCanvas8::DoDelta_AVX512_experiment104b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 32 BYTE lanes
	//
	while (destPixelOffset + 31 < m_dwBufferLength)
	{
		const __m512i top = Exp104b_AVX512_PackedPairVectorGather512(lpTransitionTable, destPixelOffset, 0);
		const __m512i bottom = Exp104b_AVX512_PackedPairVectorGather512(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i result = _mm512_castsi512_si256(Exp104b_AVX512_PackedPairMathKernel(top, bottom));

		_mm256_store_si256(
			reinterpret_cast<__m256i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			result);

		destPixelOffset += 32;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}


__forceinline __m512i Exp104c_AVX512_PackedPairVectorGather512(const byte_t* readBase, const PIXELMAP* lpTransitionTable, dword_t rowOffset)
{
	__m512i m_zero = _mm512_setzero_si512();
	//
	// Load 16 transition-table offsets.
	//
	__m512i byteOffsets0 = _mm512_load_si512(reinterpret_cast<const __m512i*>(lpTransitionTable));

	if (rowOffset)
	{
		const __m512i row = _mm512_set1_epi32(rowOffset);
		byteOffsets0 = _mm512_add_epi32(byteOffsets0, row);
	}

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(readBase);
	__m512i gathered0 = _mm512_i32gather_epi32(byteOffsets0, readBuffer32, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	const __m512i low16Mask = _mm512_set1_epi32(0x0000FFFF);

	gathered0 = _mm512_and_si512(gathered0, low16Mask);

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   8 packed words
	//
	// suitable for Exp103a_AVX2_PackedPairMathKernel().
	//

	__m512i packedWords = _mm512_packus_epi32(gathered0, m_zero);

	//
	// Fix lane ordering.
	//
	const __m512i permute = _mm512_set_epi64(7, 5, 3, 1, 6, 4, 2, 0);
	packedWords = _mm512_permutexvar_epi64(permute, packedWords);
	return packedWords;
}

__forceinline __m512i Exp104d_AVX512_PackedPairVectorGather512(const byte_t* readBase, const PIXELMAP* lpTransitionTable, dword_t rowOffset)
{
	//
	// Load 8 transition-table offsets.
	//
	__m512i pixel1Indices32 = _mm512_zextsi256_si512(_mm256_load_si256(reinterpret_cast<const __m256i*>(lpTransitionTable)));

	const __m512i permuteIndicesTT = _mm512_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7);
	const __m512i pixel13Indices32 = _mm512_permutexvar_epi32(permuteIndicesTT, pixel1Indices32);
	const __m512i gatherIndices0 = _mm512_add_epi32(pixel13Indices32, _mm512_set_epi32(rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, 0, 0, 0, 0, 0, 0, 0, 0));

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	const int* readBuffer32 = reinterpret_cast<const int*>(readBase);
	__m512i gathered0 = _mm512_i32gather_epi32(gatherIndices0, readBuffer32, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	const __m512i low16Mask = _mm512_set1_epi32(0x0000FFFF);

	gathered0 = _mm512_and_si512(gathered0, low16Mask);


	//
	// Load 8 transition-table offsets.
	//
	pixel1Indices32 = _mm512_zextsi256_si512(_mm256_load_si256(reinterpret_cast<const __m256i*>(&lpTransitionTable[8])));

	const __m512i pixel13Indices32_1 = _mm512_permutexvar_epi32(permuteIndicesTT, pixel1Indices32);
	const __m512i gatherIndices1 = _mm512_add_epi32(pixel13Indices32_1, _mm512_set_epi32(rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, rowOffset, 0, 0, 0, 0, 0, 0, 0, 0));

	//
	// Second stage:
	// Gather packed WORDs from the read buffer.
	// Unfortunately, 32bits is the smallest unit we can read.
	//
	// Gather 8 DWORDs at a time.
	//
	__m512i gathered1 = _mm512_i32gather_epi32(gatherIndices1, readBuffer32, 1);

	//
	// Need to keep only the low 16 bits
	// from each gathered DWORD.
	//
	gathered1 = _mm512_and_si512(gathered1, low16Mask); // TODO: JRDV: Do we need to mask these??

	//
	// Third Stage, Convert:
	//
	//   8 dwords
	//   +
	//   8 dwords
	//
	// into:
	//
	//   8 packed words
	//
	// suitable for Exp104d_AVX512_PackedPairMathKernel() and
	// Exp104e_AVX512nAVX2_PackedPairMathKernel.
	//

	__m512i packedWords = _mm512_packus_epi32(gathered0, gathered1);

	//
	// Fix lane ordering.
	//
	const __m512i permute = _mm512_set_epi64(7, 5, 6, 4, 3, 1, 2, 0);
	packedWords = _mm512_permutexvar_epi64(permute, packedWords);
	return packedWords;
}

__forceinline __m256i Exp104d_AVX512_PackedPairMathKernel(__m512i input)
{
	const __m512i lowMask = _mm512_set1_epi16(0x00FF);

	__m512i top = _mm512_zextsi256_si512(_mm512_extracti64x4_epi64(input, 1));
	__m512i bottom = _mm512_zextsi256_si512(_mm512_castsi512_si256(input));

	// p1 + p3
	const __m512i low = _mm512_add_epi16(
		_mm512_and_si512(top, lowMask),
		_mm512_and_si512(bottom, lowMask));

	// p2 + p4
	const __m512i high = _mm512_add_epi16(
		_mm512_srli_epi16(top, 8),
		_mm512_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m512i sum = _mm512_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m512i decayScale = _mm512_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m512i avg_decay = _mm512_mulhi_epu16(sum, decayScale);

	// 32 words -> 32 bytes
	const __m512i result = _mm512_packus_epi16(avg_decay, avg_decay);

	const __m512i permute = _mm512_set_epi64(7, 5, 3, 1, 6, 4, 2, 0);
	return _mm512_castsi512_si256(_mm512_permutexvar_epi64(permute, result));
}

__forceinline __m256i Exp104e_AVX512nAVX2_PackedPairMathKernel(__m512i input)
{
	const __m256i lowMask = _mm256_set1_epi16(0x00FF);

	__m256i top = _mm512_extracti64x4_epi64(input, 1);
	__m256i bottom = _mm512_castsi512_si256(input);

	// p1 + p3
	const __m256i low = _mm256_add_epi16(
		_mm256_and_si256(top, lowMask),
		_mm256_and_si256(bottom, lowMask));

	// p2 + p4
	const __m256i high = _mm256_add_epi16(
		_mm256_srli_epi16(top, 8),
		_mm256_srli_epi16(bottom, 8));

	// p1 + p2 + p3 + p4
	const __m256i sum = _mm256_add_epi16(low, high);

	// floor(sum * 127 / 512), using the high 16 bits of the product.
	// multiplying by 128 (and take the hi byte) instead of dividing by 512 means we get a "free division" by 4
	const __m256i decayScale = _mm256_set1_epi16(0x3F80); // 16256 = 127 * 128
	const __m256i avg_decay = _mm256_mulhi_epu16(sum, decayScale);

	// 32 words -> 32 bytes
	const __m256i result = _mm256_packus_epi16(avg_decay, avg_decay);

	const __m256i permute = _mm256_set_epi64x(3, 1, 2, 0);
	return _mm256_permutexvar_epi64(permute, result);
}

// Exp104c: Use AVX512 Gather, and AVX2 Arithmetic
void BitCanvas8::DoDelta_AVX512_experiment104c(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 16);

	//
	// Process 16 BYTE lanes
	//
	do
	{
		// TODO: Wait, is it inefficient to read the pTransition twice???
		const __m512i top = Exp104c_AVX512_PackedPairVectorGather512(readBase, pTransition, 0);
		const __m512i bottom = Exp104c_AVX512_PackedPairVectorGather512(readBase, pTransition, widthPixels);
		pTransition += 16;
		const __m128i result = Exp103a_AVX2_PackedPairMathKernel(_mm512_castsi512_si256(top), _mm512_castsi512_si256(bottom));

		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), result);

		pWrite += 16;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 16));
}

// Exp104d: Use AVX512 Gather interleaved, and AVX512 Arithmetic (at 50% Utilization)
//less TT processing
//less gather bookkeeping
//fewer gather streams
//
//Eliminate duplicated TT processing.
//
//Eliminate separate top/bottom gather
//streams.
//
//Potentially reduce register lifetime.
//
//Potentially reduce shuffle/pack
//bookkeeping.
//
//Exploit AVX512 permutes more directly.
void BitCanvas8::DoDelta_AVX512_experiment104d(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 16);

	//
	// Process 16 BYTE lanes
	//
	do
	{
		const __m512i input = Exp104d_AVX512_PackedPairVectorGather512(readBase, pTransition, widthPixels);
		pTransition += 16;
		const __m256i result = Exp104d_AVX512_PackedPairMathKernel(input);

		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(result));

		pWrite += 16;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 16));
}

// Exp104e: Use AVX512 Gather interleaved, and AVX2 Arithmetic (at 100% Utilization)
//less TT processing
//less gather bookkeeping
//fewer gather streams
//
//Eliminate duplicated TT processing.
//
//Eliminate separate top/bottom gather
//streams.
//
//Potentially reduce register lifetime.
//
//Potentially reduce shuffle/pack
//bookkeeping.
//
//Exploit AVX512 permutes more directly.
void BitCanvas8::DoDelta_AVX512_experiment104e(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 16);

	//
	// Process 16 BYTE lanes
	//
	do
	{
		const __m512i input = Exp104d_AVX512_PackedPairVectorGather512(readBase, pTransition, widthPixels);
		pTransition += 16;
		const __m256i result = Exp104e_AVX512nAVX2_PackedPairMathKernel(input);

		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(result));

		pWrite += 16;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 16));
}

// AVX2 Gather+permute, UNPACK hi/lo and HADD
void BitCanvas8::DoDelta_AVX2_experiment106a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 BYTE lanes
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		const __m256i top = Exp103b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, 0);
		const __m256i bottom = Exp103b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i result = Exp106a_AVX2_UnpackedMathKernel(top, bottom);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			_mm256_castsi256_si128(result));

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Do slightly less work by moving 2 permutes later such that we only need 1 permute
void BitCanvas8::DoDelta_AVX2_experiment106b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 BYTE lanes
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		const __m256i top = Exp106b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, 0);
		const __m256i bottom = Exp106b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i result = Exp106b_AVX2_UnpackedMathKernel(top, bottom);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			_mm256_castsi256_si128(result));

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas8::DoDelta_AVX2_experiment106c(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 BYTE lanes
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		const __m256i top = Exp106b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, 0);
		const __m256i bottom = Exp106b_AVX2_PackedPairVectorGather256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i result = Exp106c_AVX2_UnpackedMathKernel(top, bottom);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer8[destPixelOffset]),
			_mm256_castsi256_si128(result));

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas8::DoDelta_AVX2_experiment106d(const PIXELMAP* lpTransitionTable)
{
	const byte_t* readBase = m_pReadBuffer8;

	byte_t* writeBase = m_pWriteBuffer8;
	const PIXELMAP* pTransition = lpTransitionTable;

	byte_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	byte_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 16);

	//
	// Process 16 BYTE lanes
	//
	do
	{
		const __m256i top = Exp103e_AVX2_PackedPairVectorGather256(readBase, pTransition, 0);
		const __m256i bottom = Exp103e_AVX2_PackedPairVectorGather256(readBase, pTransition, widthPixels);
		pTransition += 16;
		const __m256i result = Exp106c_AVX2_UnpackedMathKernel(top, bottom);

		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(result));

		pWrite += 16;
	} while (pWrite < pWriteEnd);

	//
	// Existing scalar tail loop.
	//
	Exp100_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 16));
}

/****************************************************************************
 *
 * CopyTo8
 *
 ****************************************************************************/
void    BitCanvas8::CopyTo8(void* lpSurface, const dword_t nDeadSpace)
{
	byte_t* lpSurface2 = (byte_t*)lpSurface;
	byte_t* lpBuffer = m_pReadBuffer8;


	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = *lpBuffer++;
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}

/****************************************************************************
 *
 * CopyTo16
 *
 ****************************************************************************/
void    BitCanvas8::CopyTo16(void* lpSurface, const dword_t nDeadSpace)
{
	word_t* lpSurface2 = (word_t*)lpSurface;
	byte_t* lpBuffer = m_pReadBuffer8;


	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = RGB16(
								r32to16(GetRed(*lpBuffer)),
								g32to16(GetGreen(*lpBuffer)),
								b32to16(GetBlue(*lpBuffer++))
								);
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}

/****************************************************************************
 *
 * CopyTo24
 *
 ****************************************************************************/
void    BitCanvas8::CopyTo24(void* lpSurface, const dword_t nDeadSpace)
{
	byte_t* lpSurface2 = (byte_t*)lpSurface;
	byte_t* lpBuffer = m_pReadBuffer8;


	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = GetRed(*lpBuffer);
			*lpSurface2++ = GetGreen(*lpBuffer);
			*lpSurface2++ = GetBlue(*lpBuffer++);
		}

		//skip over the cache area
		lpSurface2 += 3 * nDeadSpace;
	}
}

/****************************************************************************
 *
 * CopyTo32
 *
 ****************************************************************************/
void    BitCanvas8::CopyTo32(void* lpSurface, const dword_t nDeadSpace)
{
	dword_t* lpSurface2 = (dword_t*)lpSurface;
	byte_t*  lpBuffer = m_pReadBuffer8;


	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = RGB32(GetRed(*lpBuffer), GetGreen(*lpBuffer), GetBlue(*lpBuffer++));
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}













/****************************************************************************
 ****************************************************************************
 *
 * BitCanvas16
 *
 ****************************************************************************
 ****************************************************************************/

 /****************************************************************************
  *
  * BitCanvas16
  *
  ****************************************************************************/
BitCanvas16::BitCanvas16(const dword_t dwWidth, const dword_t dwHeight,
	const TWEENDESCRIPTION& td)
	: BitCanvas(dwWidth, dwHeight, 16, td)
{
}


/****************************************************************************
 *
 * PutPixel
 *
 ****************************************************************************/
void BitCanvas16::PutPixel(const dword_t pixelOffset, const byte_t color)
{
	m_pWriteBuffer16[pixelOffset] = (word_t)RGB16(r32to16(GetRed(color)),
		g32to16(GetGreen(color)),
		b32to16(GetBlue(color)));
}

/****************************************************************************
 *
 * PutPixel
 *
 ****************************************************************************/
void BitCanvas16::PutPixel(const dword_t pixelOffset, const word_t pixel_width, const byte_t color)
{
	word_t    i;

	for (i = 0; i < pixel_width; i++)
		m_pWriteBuffer16[pixelOffset + i] = (word_t)RGB16(r32to16(GetRed(color)),
			g32to16(GetGreen(color)),
			b32to16(GetBlue(color)));
}



/****************************************************************************
 *
 * GetPixel
 *
 ****************************************************************************/
dword_t BitCanvas16::GetPixel(const dword_t pixelOffset)
{
	return m_pReadBuffer16[pixelOffset];
}


// DISPATCH:

void BitCanvas16::DoDelta_cpp(const PIXELMAP* lpTransitionTable)
{
	DoDelta_cpp_BASELINE_WITH_DECAY_63(lpTransitionTable);
}

void BitCanvas16::DoDelta_x86(const PIXELMAP* lpTransitionTable)
{
	DoDelta_cpp_OPTIMIZED_WITH_DECAY_63(lpTransitionTable);
}

void BitCanvas16::DoDelta_MMX(const PIXELMAP* lpTransitionTable)
{
	// Since I will never implement an MMX routine for 16bit color, as SSE2 is a baseline
	// requirement for Windows x64, I'll use this as a convenient place
	// for greenshift correction version (for easy reference)
	DoDelta_cpp_OPTIMIZED_WITH_DECAY_63_AND_GREENSHIFT_CORRECTION(lpTransitionTable);
}

void BitCanvas16::DoDelta_SSE2(const PIXELMAP* lpTransitionTable)
{
	DoDelta_SSE2_experiment2(lpTransitionTable);
}

void BitCanvas16::DoDelta_SSSE3(const PIXELMAP* lpTransitionTable)
{
	DoDelta_SSSE3_experiment5d_Mask(lpTransitionTable);
}

void BitCanvas16::DoDelta_SSE41(const PIXELMAP* lpTransitionTable)
{
	DoDelta_SSSE3_experiment5d_Shift(lpTransitionTable);
}

void BitCanvas16::DoDelta_AVX2(const PIXELMAP* lpTransitionTable)
{
	DoDelta_AVX2_experiment8c(lpTransitionTable);
}

void BitCanvas16::DoDelta_AVX512(const PIXELMAP* lpTransitionTable)
{
	DoDelta_AVX512_experiment11a_Shift(lpTransitionTable);
}

void BitCanvas16::DoDelta_Preset7(const PIXELMAP* lpTransitionTable)
{
	DoDelta_AVX512_experiment11a_Mask(lpTransitionTable);
}
void BitCanvas16::DoDelta_Preset8(const PIXELMAP* lpTransitionTable)
{
	DoDelta_AVX512_experiment10a(lpTransitionTable);
}
void BitCanvas16::DoDelta_Preset9(const PIXELMAP* lpTransitionTable)
{
	DoDelta_SSSE3_experiment6b_Shift(lpTransitionTable);
}

// IMPLEMENTATIONS:

/****************************************************************************
 * @brief This is a baseline/REFERENCE implementation of the straightforward
 * algorithm for 16bit color.
 *
 * I expect to use one of the more optimized implementations.
 *
 * pre: delta fields are precalculated
 *
 * No decay. Just average. This is faster than decay.
 *
 * VERIFIED ACCURATE.
 *
 * VERIFIED BAD IDEA: it often works fine, but periodically gets LARGE sections
 * of a single color which don't decay, so I think "No Decay" is probably a bad idea.
 * NoDecay does not guarantee convergence. Large areas of a single color can
 * get stuck for a while and not continually fade/dissapate/decay every frame.
 * Implementation is DEPRECATED outside of testing/verification and research.
 ****************************************************************************/
void BitCanvas16::DoDelta_cpp_BASELINE_NO_DECAY(const PIXELMAP* lpTransitionTable)
{
	dword_t  pixelOffset = 0;
	dword_t  pixel, pixel3;
	word_t   p1, p2, p3, p4;
	dword_t  bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	do
	{
		pixel = lpTransitionTable[pixelOffset];
		pixel3 = pixel + m_dwBufferWidth;
		p1 = m_pReadBuffer16[pixel];
		p2 = m_pReadBuffer16[pixel + 1];
		p3 = m_pReadBuffer16[pixel3];
		p4 = m_pReadBuffer16[pixel3 + 1];

		m_pWriteBuffer16[pixelOffset] =
			RGB16(
				((RFromRGB16(p1) + RFromRGB16(p2) + RFromRGB16(p3) + RFromRGB16(p4)) DECAY16),
				((GFromRGB16(p1) + GFromRGB16(p2) + GFromRGB16(p3) + GFromRGB16(p4)) DECAY16),
				((BFromRGB16(p1) + BFromRGB16(p2) + BFromRGB16(p3) + BFromRGB16(p4)) DECAY16)
			);

		pixelOffset++;
	} while (pixelOffset < bufferLength);
}

/****************************************************************************
 * @brief This is a baseline/REFERENCE implementation of the straightforward
 * algorithm for 16bit color.
 *
 * I expect to use one of the more optimized implementations.
 *
 * pre: delta fields are precalculated
 *
 * Decay to black, same value as 32bit (which may take longer and therefore not look the same).
 *
 * Numerically compared to 8bit grayscale, with the idea that the "ideal" 16bit (and 32bit)
 * decay values would produce the same rate. It turns out that's impossible in 16bit.
 *
 * NOTE: 8bit takes around 190 frames to decay to black (at 127/128 decay).
 * 16bit takes a MAXIMUM of 62 frames to decay to black.
 * There is no benefit to use a smaller decay like 1023/1024, as it decays
 * at the same rate as 63/64, the slowest decay ratio possible given RGB565 bit precision.
 * Furthermore, this decay is identical to subtracting 1 before dividing by
 * 4 for the average, which presents an optimization opportunity.
 * If substraction produces the same result, then why multiply at all?
 *
 * VERIFIED ACCURATE.
 ****************************************************************************/
void BitCanvas16::DoDelta_cpp_BASELINE_WITH_DECAY_63(const PIXELMAP* lpTransitionTable)
{
	dword_t  pixelOffset = 0;
	dword_t  pixel, pixel3;
	word_t   p1, p2, p3, p4;
	dword_t  bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	do
	{
		pixel = lpTransitionTable[pixelOffset];
		pixel3 = pixel + m_dwBufferWidth;
		p1 = m_pReadBuffer16[pixel];
		p2 = m_pReadBuffer16[pixel + 1];
		p3 = m_pReadBuffer16[pixel3];
		p4 = m_pReadBuffer16[pixel3 + 1];

		m_pWriteBuffer16[pixelOffset] =
			RGB16(
				(((RFromRGB16(p1) + RFromRGB16(p2) + RFromRGB16(p3) + RFromRGB16(p4)) * 63) >> 8),
				(((GFromRGB16(p1) + GFromRGB16(p2) + GFromRGB16(p3) + GFromRGB16(p4)) * 63) >> 8),
				(((BFromRGB16(p1) + BFromRGB16(p2) + BFromRGB16(p3) + BFromRGB16(p4)) * 63) >> 8)
			);

		pixelOffset++;
	} while (pixelOffset < bufferLength);
}

/****************************************************************************
 * @brief This is a baseline/REFERENCE implementation of the straightforward
 * algorithm for 16bit color.
 *
 * I expect to use one of the more optimized implementations.
 *
 * pre: delta fields are precalculated
 *
 * 31/32 would decay faster to black. Unsure if I like. Want to more
 * closely match the 8bit fade curve, which would be slower than 63/64,
 * but that doesn't seem feasible.
 *
 * NOTE: Just for testing and experimentation, NOT for production use!
 *
 ****************************************************************************/
void BitCanvas16::DoDelta_cpp_BASELINE_WITH_DECAY(const PIXELMAP* lpTransitionTable, dword_t decayNumerator, dword_t decayDenominator)
{
	dword_t  pixelOffset = 0;
	dword_t  pixel, pixel3;
	word_t   p1, p2, p3, p4;
	dword_t  bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	do
	{
		pixel = lpTransitionTable[pixelOffset];
		pixel3 = pixel + m_dwBufferWidth;
		p1 = m_pReadBuffer16[pixel];
		p2 = m_pReadBuffer16[pixel + 1];
		p3 = m_pReadBuffer16[pixel3];
		p4 = m_pReadBuffer16[pixel3 + 1];

		if (decayNumerator == 0)
		{
			DoDelta_cpp_OPTIMIZED_WITH_DECAY_63_AND_GREENSHIFT_CORRECTION(lpTransitionTable);
		}
		else if (decayDenominator > 0)
		{
			m_pWriteBuffer16[pixelOffset] =
				RGB16(
					byte_t(((RFromRGB16(p1) + RFromRGB16(p2) + RFromRGB16(p3) + RFromRGB16(p4)) * decayNumerator) / (4 * decayDenominator)),
					byte_t(((GFromRGB16(p1) + GFromRGB16(p2) + GFromRGB16(p3) + GFromRGB16(p4)) * decayNumerator) / (4 * decayDenominator)),
					byte_t(((BFromRGB16(p1) + BFromRGB16(p2) + BFromRGB16(p3) + BFromRGB16(p4)) * decayNumerator) / (4 * decayDenominator))
				);
		}
		else
		{
			// EXPERIMENTAL, just subtract 1 before average
			// NOTE: This behaves IDENTICALLY to decay 63/64, but may be faster
			m_pWriteBuffer16[pixelOffset] =
				RGB16(
					byte_t(((RFromRGB16(p1) + RFromRGB16(p2) + RFromRGB16(p3) + RFromRGB16(p4)) - 1) / (4)),
					byte_t(((GFromRGB16(p1) + GFromRGB16(p2) + GFromRGB16(p3) + GFromRGB16(p4)) - 1) / (4)),
					byte_t(((BFromRGB16(p1) + BFromRGB16(p2) + BFromRGB16(p3) + BFromRGB16(p4)) - 1) / (4))
				);

		}

		pixelOffset++;
	} while (pixelOffset < bufferLength);
}

/****************************************************************************
 * @brief This is a REFERENCE implementation used for 16bit color;
 * optimized
 *
 * pre: delta fields are precalculated
 *
 * TODO: JRDV: Need to determine why it doesn't match the BASELINE!
 *
 * VERIFIED ACCURATE w.r.t. BitCanvas16::DoDelta_cpp_BASELINE_NO_DECAY
 *
 * VERIFIED BAD IDEA: it often works fine, but periodically gets LARGE sections
 * of a single color which don't decay, so I think "No Decay" is probably a bad idea.
 * NoDecay does not guarantee convergence. Large areas of a single color can
 * get stuck for a while and not continually fade/dissapate/decay every frame.
 * Implementation is DEPRECATED outside of testing/verification and research.
 ****************************************************************************/
void BitCanvas16::DoDelta_cpp_OPTIMIZED_NO_DECAY(const PIXELMAP* lpTransitionTable)
{
	dword_t  destPixelOffset = 0;  /* initialize destination pixel offset */
	dword_t  srcPixelOffset, srcPixelOffset3;
	dword_t  srcPixel12, srcPixel34;
	dword_t  redHi, redLow;
	dword_t  greenHi, greenLow;
	dword_t  blueHi, blueLow;
	dword_t  destPixel;

	/*
	 * the source pixel actually consists of 4 pixels, the RGB components of
	 * which must be averaged to find the value for the destination pixel.
	 *
	 * the 4 pixels are numbered as follows:
	 *     p1 | p2
	 *     ---+---
	 *     p3 | p4
	 *
	 *  p1 and p3 are considered the "high pixels"
	 *  p2 and p4 are the low pixels, since they are stored in the high order
	 *  bits and low order bits of a DWORD respectively.
	 *
	 * the below code may be a little confusing, because of the way I acquire
	 * the pixel values, and then average them.
	 *
	 * Exploiting the fact memory reads access 32 bits of
	 * information, and each pixel is 16 bits, the code is written to read in
	 * two pixels using a single memory read.  Memory access is one of the
	 * slowest operations, so any reduction in those operations can
	 * potentially speed things up significantly.
	 *
	 * Another optimization was using "clever data structure" to use
	 * 2 additions to perform the work of 3 additions
	 */
	do
	{
		srcPixelOffset = lpTransitionTable[destPixelOffset]; /* p1 offset */
		srcPixelOffset3 = srcPixelOffset + m_dwBufferWidth;  /* p3 offset */

		/* get the packed p1p2 and p3p4 values */
		srcPixel12 = *(dword_t*)(&(m_pReadBuffer16[srcPixelOffset]));
		srcPixel34 = *(dword_t*)(&(m_pReadBuffer16[srcPixelOffset3]));

		/* RED:
		 * this next line does a lot.
		 *
		 * 1) mask the red bits.
		 *    there are two pixels in each DWORD so 0xF800F800 is necessary to
		 *    clear the green and blue bits in both pixels.
		 *
		 * 2) shift each packed red pixel 2 bits to the right
		 *    effectively dividing by 4 for averaging the pixels
		 *
		 * 3) sum the two packed pixels.
		 *    this may be the most confusing part.
		 *    Since the pixel data is packed, a single addition can sum the
		 *    two high pixels and the two low pixels in parallel
		 */
		 // NOTE: Divide RED first, so we don't overflow when adding.
		redLow = ((srcPixel12 & 0xF800F800) >> 2) +
			((srcPixel34 & 0xF800F800) >> 2);

		/* the next step is to unpack the pixel data,
		 * so get the high pixel data into the low bits
		 */
		redHi = redLow >> 16;

		/*
		 * sum the high order sum and low order sum, and mask to red bits only
		 */
		destPixel = (redLow + redHi) & 0xF800;


		/* GREEN:
		 * this next line does a lot.  And is slightly different from red
		 *
		 * 1) mask the green bits.
		 *    there are two pixels in each DWORD so 0x07E007E0 is necessary to
		 *    clear the red and blue bits in both pixels.
		 *
		 * 2) sum the two packed pixels.
		 *
		 * 3) shift the packed green sum pixel 2 bits to the right
		 *    effectively dividing by 4 for averaging the pixels
		 */
		 // NOTE: Green should add and divide to combine
		greenLow = (((srcPixel12 & 0x07E007E0)) +
			((srcPixel34 & 0x07E007E0))) >> 2;

		greenHi = greenLow >> 16;  /* unpack the high order green pixel data */

		/*
		 * sum the hi and low green data,
		 * mask it to the green bits only,
		 * and then or the green bits with the red in the destination pixel
		 */
		destPixel |= ((greenLow + greenHi)) & 0x07E0;


		/* BLUE:
		 * this next line does a lot.  And different from either red or green
		 *
		 * 1) mask the blue bits.
		 *    there are two pixels in each DWORD so 0x001F001F is necessary to
		 *    clear the red and green bits in both pixels.
		 *
		 * 2) sum the two packed pixels.
		 */
		 // NOTE: Add BLUE first, so we don't drop bits by dividing early.
		blueLow = ((srcPixel12 & 0x001F001F)) +
			((srcPixel34 & 0x001F001F));

		blueHi = blueLow >> 16;  /* unpack the high order blue pixel data */

		/*
		 * this next line does more than either red or green
		 *
		 * 1) sum the hi and low blue data
		 *
		 * 2) average the blue pixel data
		 *
		 * 3) mask it to the blue bits only
		 *
		 * 4) or the blue bits into the destination pixel
		 */
		destPixel |= ((blueLow + blueHi) >> 2) & 0x001F;



		/*
		 * write the destination pixel data to the destination pixel
		 */
		m_pWriteBuffer16[destPixelOffset] = (word_t)destPixel;


		/* progress to the next pixel */
		destPixelOffset++;
	} while (destPixelOffset < m_dwBufferLength);
}

dword_t CalculateExpectedPackedDomainPixel(dword_t  srcPixel12, dword_t srcPixel34)
{
	dword_t  redHi, redLow;
	dword_t  greenHi, greenLow;
	dword_t  blueHi, blueLow;
	dword_t  destPixel;

	/*
	 * the source pixel actually consists of 4 pixels, the RGB components of
	 * which must be averaged to find the value for the destination pixel.
	 *
	 * the 4 pixels are numbered as follows:
	 *     p1 | p2
	 *     ---+---
	 *     p3 | p4
	 *
	 *  p1 and p3 are considered the "high pixels"
	 *  p2 and p4 are the low pixels, since they are stored in the high order
	 *  bits and low order bits of a DWORD respectively.
	 *
	 * the below code may be a little confusing, because of the way I acquire
	 * the pixel values, and then average them.
	 *
	 * Exploiting the fact memory reads access 32 bits of
	 * information, and each pixel is 16 bits, the code is written to read in
	 * two pixels using a single memory read.  Memory access is one of the
	 * slowest operations, so any reduction in those operations can
	 * potentially speed things up significantly.
	 *
	 * Another optimization was using "clever data structure" to use
	 * 2 additions to perform the work of 3 additions
	 */

	 /* RED:
	  * this next line does a lot.
	  *
	  * 1) mask the red bits.
	  *    there are two pixels in each DWORD so 0xF800F800 is necessary to
	  *    clear the green and blue bits in both pixels.
	  *
	  * 2) shift each packed red pixel 2 bits to the right
	  *    effectively dividing by 4 for averaging the pixels
	  *    NOTE: THIS IS IMPORTANT! Dividing first means we don't overflow when adding
	  *
	  * 3) sum the two packed pixels.
	  *    this may be the most confusing part.
	  *    Since the pixel data is packed, a single addition can sum the
	  *    two high pixels and the two low pixels in parallel
	  */
	  // NOTE: Divide RED first, so we don't overflow when adding.
	redLow = ((srcPixel12 & 0xF800F800) >> 2) +
		((srcPixel34 & 0xF800F800) >> 2);

	/* the next step is to unpack the pixel data,
	 * so get the high pixel data into the low bits
	 */
	redHi = redLow >> 16;

	/*
	 * sum the high order sum and low order sum, and mask to red bits only
	 */
	destPixel = (((redLow + redHi) * 63) >> 6) & 0xF800;


	/* GREEN:
	 * this next line does a lot.  And is slightly different from red
	 *
	 * 1) mask the green bits.
	 *    there are two pixels in each DWORD so 0x07E007E0 is necessary to
	 *    clear the red and blue bits in both pixels.
	 *
	 * 2) sum the two packed pixels.
	 *
	 * 3) shift the packed green sum pixel 2 bits to the right
	 *    effectively dividing by 4 for averaging the pixels
	 */
	 // NOTE: Green should add and divide to combine
	greenLow = (((srcPixel12 & 0x07E007E0)) +
		((srcPixel34 & 0x07E007E0)));
	greenHi = greenLow >> 16;  /* unpack the high order green pixel data */

	/*
	 * sum the hi and low green data,
	 * mask it to the green bits only,
	 * and then or the green bits with the red in the destination pixel
	 */
	destPixel |= (((greenLow + greenHi) * 63) >> 8) & 0x07E0;


	/* BLUE:
	 * this next line does a lot.  And different from red
	 *
	 * 1) mask the blue bits.
	 *    there are two pixels in each DWORD so 0x001F001F is necessary to
	 *    clear the red and green bits in both pixels.
	 *
	 * 2) sum the two packed pixels.
	 *
	 * The math is asymmetric between RED and GREEN/BLUE channels because
	 * dividing first would potentially TRUNCATE some blue bits.
	 */
	 // NOTE: Add BLUE first, so we don't drop bits by dividing early.
	blueLow = ((srcPixel12 & 0x001F001F)) +
		((srcPixel34 & 0x001F001F));

	blueHi = blueLow >> 16;  /* unpack the high order blue pixel data */

	/*
	 * this next line does more than red
	 *
	 * 1) sum the hi and low blue data
	 *
	 * 2) average the blue pixel data
	 *
	 * 3) mask it to the blue bits only
	 *
	 * 4) `OR` the blue bits into the destination pixel
	 */
	destPixel |= (((blueLow + blueHi) * 63) >> 8) & 0x001F;

	return destPixel;
}


/****************************************************************************
 * @brief This is the DEFAULT implementation used for 16bit color;
 * optimized
 *
 * pre: delta fields are precalculated
 *
 * Intention was to try to combat the "greenshift" effect by decaying the green channel slightly faster.
 *
 * VERIFIED ACCURATE w.r.t. BitCanvas16::DoDelta_cpp_BASELINE_WITH_DECAY_63
 ****************************************************************************/
void    BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63(const PIXELMAP* lpTransitionTable)
{
	dword_t  destPixelOffset = 0;  /* initialize destination pixel offset */
	dword_t  srcPixelOffset, srcPixelOffset3;
	dword_t  srcPixel12, srcPixel34;
	dword_t  redHi, redLow;
	dword_t  greenHi, greenLow;
	dword_t  blueHi, blueLow;
	dword_t  destPixel;


	/*
	 * the source pixel actually consists of 4 pixels, the RGB components of
	 * which must be averaged to find the value for the destination pixel.
	 *
	 * the 4 pixels are numbered as follows:
	 *     p1 | p2
	 *     ---+---
	 *     p3 | p4
	 *
	 *  p1 and p3 are considered the "high pixels"
	 *  p2 and p4 are the low pixels, since they are stored in the high order
	 *  bits and low order bits of a DWORD respectively.
	 *
	 * the below code may be a little confusing, because of the way I acquire
	 * the pixel values, and then average them.
	 *
	 * Exploiting the fact memory reads access 32 bits of
	 * information, and each pixel is 16 bits, the code is written to read in
	 * two pixels using a single memory read.  Memory access is one of the
	 * slowest operations, so any reduction in those operations can
	 * potentially speed things up significantly.
	 *
	 * Another optimization was using "clever data structure" to use
	 * 2 additions to perform the work of 3 additions
	 */
	do
	{
		srcPixelOffset = lpTransitionTable[destPixelOffset]; /* p1 offset */
		srcPixelOffset3 = srcPixelOffset + m_dwBufferWidth;  /* p3 offset */

		/* get the packed p1p2 and p3p4 values */
		srcPixel12 = *(dword_t*)(&(m_pReadBuffer16[srcPixelOffset]));
		srcPixel34 = *(dword_t*)(&(m_pReadBuffer16[srcPixelOffset3]));

		/* RED:
		 * this next line does a lot.
		 *
		 * 1) mask the red bits.
		 *    there are two pixels in each DWORD so 0xF800F800 is necessary to
		 *    clear the green and blue bits in both pixels.
		 *
		 * 2) shift each packed red pixel 2 bits to the right
		 *    effectively dividing by 4 for averaging the pixels
		 *    NOTE: THIS IS IMPORTANT! Dividing first means we don't overflow when adding
		 *
		 * 3) sum the two packed pixels.
		 *    this may be the most confusing part.
		 *    Since the pixel data is packed, a single addition can sum the
		 *    two high pixels and the two low pixels in parallel
		 */
		 // NOTE: Divide RED first, so we don't overflow when adding.
		redLow = ((srcPixel12 & 0xF800F800) >> 2) +
			((srcPixel34 & 0xF800F800) >> 2);

		/* the next step is to unpack the pixel data,
		 * so get the high pixel data into the low bits
		 */
		redHi = redLow >> 16;

		/*
		 * sum the high order sum and low order sum, and mask to red bits only
		 */
		destPixel = (((redLow + redHi) * 63) >> 6) & 0xF800;


		/* GREEN:
		 * this next line does a lot.  And is slightly different from red
		 *
		 * 1) mask the green bits.
		 *    there are two pixels in each DWORD so 0x07E007E0 is necessary to
		 *    clear the red and blue bits in both pixels.
		 *
		 * 2) sum the two packed pixels.
		 *
		 * 3) shift the packed green sum pixel 2 bits to the right
		 *    effectively dividing by 4 for averaging the pixels
		 */
		 // NOTE: Green should add and divide to combine
		greenLow = (((srcPixel12 & 0x07E007E0)) +
			((srcPixel34 & 0x07E007E0)));
		greenHi = greenLow >> 16;  /* unpack the high order green pixel data */

		/*
		 * sum the hi and low green data,
		 * mask it to the green bits only,
		 * and then or the green bits with the red in the destination pixel
		 */
		destPixel |= (((greenLow + greenHi) * 63) >> 8) & 0x07E0;


		/* BLUE:
		 * this next line does a lot.  And different from red
		 *
		 * 1) mask the blue bits.
		 *    there are two pixels in each DWORD so 0x001F001F is necessary to
		 *    clear the red and green bits in both pixels.
		 *
		 * 2) sum the two packed pixels.
		 *
		 * The math is asymmetric between RED and GREEN/BLUE channels because
		 * dividing first would potentially TRUNCATE some blue bits.
		 */
		 // NOTE: Add BLUE first, so we don't drop bits by dividing early.
		blueLow = ((srcPixel12 & 0x001F001F)) +
			((srcPixel34 & 0x001F001F));

		blueHi = blueLow >> 16;  /* unpack the high order blue pixel data */

		/*
		 * this next line does more than red
		 *
		 * 1) sum the hi and low blue data
		 *
		 * 2) average the blue pixel data
		 *
		 * 3) mask it to the blue bits only
		 *
		 * 4) `OR` the blue bits into the destination pixel
		 */
		destPixel |= (((blueLow + blueHi) * 63) >> 8) & 0x001F;



				/*
				 * write the destination pixel data to the destination pixel
				 */
		m_pWriteBuffer16[destPixelOffset] = (word_t)destPixel;


		/* progress to the next pixel */
		destPixelOffset++;
	} while (destPixelOffset < m_dwBufferLength);
}

/****************************************************************************
 * @brief This is the CANDIDATE implementation used for 16bit color;
 * optimized
 *
 * pre: delta fields are precalculated
 *
 * Intention was to try to combat the "greenshift" effect by decaying the green channel slightly faster.
 *
 * At 63/64 decay rate:
 * RED and BLUE converge to zero/black afetr 30 frames.
 * GREEN converges to zero/black after 62 frames.
 * At 14/15 decay rate:
 * GREEN converges to black after 30 frames (but has terrible artifacting)
 * At 15/16 decay rate:
 * GREEN converges to black after 32 frames (and has no noticable artifacting)
 * Therefore, 15/16 decay rate for GREEN is the current candidate for counteracting the greenshift effect.
 *
 ****************************************************************************/
void    BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63_AND_GREENSHIFT_CORRECTION(const PIXELMAP* lpTransitionTable)
{
	dword_t  destPixelOffset = 0;  /* initialize destination pixel offset */
	dword_t  srcPixelOffset, srcPixelOffset3;
	dword_t  srcPixel12, srcPixel34;
	dword_t  redHi, redLow;
	dword_t  greenHi, greenLow;
	dword_t  blueHi, blueLow;
	dword_t  destPixel;


	/*
	 * the source pixel actually consists of 4 pixels, the RGB components of
	 * which must be averaged to find the value for the destination pixel.
	 *
	 * the 4 pixels are numbered as follows:
	 *     p1 | p2
	 *     ---+---
	 *     p3 | p4
	 *
	 *  p1 and p3 are considered the "high pixels"
	 *  p2 and p4 are the low pixels, since they are stored in the high order
	 *  bits and low order bits of a DWORD respectively.
	 *
	 * the below code may be a little confusing, because of the way I acquire
	 * the pixel values, and then average them.
	 *
	 * Exploiting the fact memory reads access 32 bits of
	 * information, and each pixel is 16 bits, the code is written to read in
	 * two pixels using a single memory read.  Memory access is one of the
	 * slowest operations, so any reduction in those operations can
	 * potentially speed things up significantly.
	 *
	 * Another optimization was using "clever data structure" to use
	 * 2 additions to perform the work of 3 additions
	 */
	do
	{
		srcPixelOffset = lpTransitionTable[destPixelOffset]; /* p1 offset */
		srcPixelOffset3 = srcPixelOffset + m_dwBufferWidth;  /* p3 offset */

		/* get the packed p1p2 and p3p4 values */
		srcPixel12 = *(dword_t*)(&(m_pReadBuffer16[srcPixelOffset]));
		srcPixel34 = *(dword_t*)(&(m_pReadBuffer16[srcPixelOffset3]));

		/* RED:
		 * this next line does a lot.
		 *
		 * 1) mask the red bits.
		 *    there are two pixels in each DWORD so 0xF800F800 is necessary to
		 *    clear the green and blue bits in both pixels.
		 *
		 * 2) shift each packed red pixel 2 bits to the right
		 *    effectively dividing by 4 for averaging the pixels
		 *
		 * 3) sum the two packed pixels.
		 *    this may be the most confusing part.
		 *    Since the pixel data is packed, a single addition can sum the
		 *    two high pixels and the two low pixels in parallel
		 */
		 // NOTE: Divide RED first, so we don't overflow when adding.
		redLow = ((srcPixel12 & 0xF800F800) >> 2) +
			((srcPixel34 & 0xF800F800) >> 2);

		/* the next step is to unpack the pixel data,
		 * so get the high pixel data into the low bits
		 */
		redHi = redLow >> 16;

		/*
		 * sum the high order sum and low order sum, and mask to red bits only
		 */
		destPixel = (((redLow + redHi) * 63) >> 6) & 0xF800;


		/* GREEN:
		 * this next line does a lot.  And is slightly different from red
		 *
		 * 1) mask the green bits.
		 *    there are two pixels in each DWORD so 0x07E007E0 is necessary to
		 *    clear the red and blue bits in both pixels.
		 *
		 * 2) sum the two packed pixels.
		 *
		 * 3) shift the packed green sum pixel 2 bits to the right
		 *    effectively dividing by 4 for averaging the pixels
		 */
		 // NOTE: Green should add and divide to combine (DO WE NEED TO DIVIDE FIRST TO ENSURE NO OVERFLOW DURING MULTIPLY? It gets more complex with decay and green correction)
		greenLow = (((srcPixel12 & 0x07E007E0)) +
			((srcPixel34 & 0x07E007E0))) >> (2);
		greenHi = greenLow >> 16;  /* unpack the high order green pixel data */

		/*
		 * sum the hi and low green data,
		 * mask it to the green bits only,
		 * and then or the green bits with the red in the destination pixel
		 *
		 * NOTE: I tried using 14/15 for greenshift correction, and it ended up with bizarre artifacting.
		 * I bet the numbers don't fit exactly in the mack space for green: 0x07E0 (but that doesn't make sense... it _should_ work)
		 * So, I tried using 15/16 for greenshift correction, has no noticable problems. I'll save this off as a likely candidate.
		 */
		//destPixel |= ((((greenLow + greenHi) * 14) / 15) << 3) & 0x07E0;
		//destPixel |= ((((greenLow + greenHi) * 15) / 16) << 3) & 0x07E0;
		//destPixel |= ((((greenLow + greenHi) * 63) / 64) << 3) & 0x07E0;
		//destPixel |= ((((greenLow + greenHi) * 14) / 15)) & 0x07E0;
		destPixel |= ((((greenLow + greenHi) * 15) / 16)) & 0x07E0;


		/* BLUE:
		 * this next line does a lot.  And different from either red or green
		 *
		 * 1) mask the blue bits.
		 *    there are two pixels in each DWORD so 0x001F001F is necessary to
		 *    clear the red and green bits in both pixels.
		 *
		 * 2) sum the two packed pixels.
		 */
		 // NOTE: Add BLUE first, so we don't drop bits by dividing early.
		blueLow = ((srcPixel12 & 0x001F001F)) +
			((srcPixel34 & 0x001F001F));

		blueHi = blueLow >> 16;  /* unpack the high order blue pixel data */

		/*
		 * this next line does more than either red or green
		 *
		 * 1) sum the hi and low blue data
		 *
		 * 2) average the blue pixel data
		 *
		 * 3) mask it to the blue bits only
		 *
		 * 4) or the blue bits into the destination pixel
		 */
		destPixel |= (((blueLow + blueHi)*63) >> 8) & 0x001F;



				/*
				 * write the destination pixel data to the destination pixel
				 */
		m_pWriteBuffer16[destPixelOffset] = (word_t)destPixel;


		/* progress to the next pixel */
		destPixelOffset++;
	} while (destPixelOffset < m_dwBufferLength);
}


//Exp1 = SSE2 proof of concept
//Exp2 = SSE2 conventional SIMD winner
//Exp2b = SSE2 vector load (a.k.a. Backport the idea of Exp7b-B2) (SKIPPED)
//Exp2c = Source-vector construction investigation (future)
//Exp3 = Reduce the number of gathers (REJECTED)
//Exp4 = SSE2 narrower SIMD experiment
//Exp5 = SSE41 packed-domain SIMD winner
//Exp5b = SSE2 packed-domain SIMD (simulate SSE41 instructions)
//Exp5c = SSE41 vector load (a.k.a. Backport the idea of Exp7b-B2) (REJECTED)
//Exp5d = SSSE3 Adapt pseudo-SIMD to native SIMD
//Exp6 = SSE41 wider-store follow-on experiment
//Exp6b = SSSE3 Batched-write variant of Exp5d.
//Exp7a = AVX2 proof of concept (primitive)
//Exp7b-A = AVX2 Temporary array construction (REJECTED)
//Exp7b-B1 = AVX2 actual AVX2 gather + scalar load (REJECTED)
//Exp7b-B2 = AVX2 actual AVX2 gather + vector load
//Exp7c = AVX2 store-throughput investigation
//Exp7d = AVX2 Adapt pseudo-SIMD to native SIMD (a.k.a. Exp5d to AVX)
//Exp8a = AVX2 Scalar Gather with traditional Arithmetic (reference)
//Exp8b = AVX2 Gather + Vector Load + traditional Arithmetic
//Exp8c = AVX2 investigate improvements Exp8b by reducing register pressure
//Exp9 = RESERVED, for a potential future AVX2 experiment
//Exp10 = AVX-512 Traditional Arithmetic investigation (port Exp8c)
//Exp11 = AVX-512 Adapt pseudo-SIMD to native SIMD

// SIMD Experiment Lineage
//
// Exp1 = 8-pixel SSE2 using temporary gather arrays
// Exp2 = 8-pixel SSE2 using direct vector construction (_mm_set_epi16)
// Exp2b = SKIPPED for the same reason we skipped Exp3, the compiler already vectorizes loading 4 DWORD offsets at once and stores to p[])
// Exp2c = Can we reduce the cost of building a/b/c/d? (future)
// Exp3 = (SKIPPED / superseded after disassembly review): Parallelize reads by using DWORDs instead of multiple WORDs
// Exp4 = 4-pixel SSE2 variant
//
// Exp5 = 4-pixel packed-DWORD SIMD (Packed-Domain Arithmetic)
//        (my original DWORD pseudo-SIMD algorithm from
//         DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
//         parallelized into 32-bit SIMD lanes)
//
// Exp5b = 4-pixel packed-DWORD SIMD (Packed-Domain Arithmetic)
//        (simulate SSE41 instructions)
//
// Exp5c = 4-pixel packed-DWORD SIMD, Direct SIMD transition-table load investigation
//        (a.k.a. Backport the idea of Exp7b-B2, a vectorized load).
//
// Exp5d = 4-pixel packed-DWORD SIMD, Adapt pseudo-SIMD to native SIMD,
//        PackedDomain load, with simpler full native SIMD SSSE3 instructions.
//        Adapt the pseudo-SIMD (scalar operations simulating SIMD within 32bit lanes)
//          directly to full native SIMD for all operations.
//
// Exp6 - 8-pixel packed-DWORD SIMD (Packed-Domain Arithmetic)
//        (2 × Exp5 results combined into a single 128-bit write)
//
// Exp6b - 8-pixel packed-DWORD native SIMD
//        Batched-write variant of Exp5d (full native SIMD).
//        Does this relieve the register pressure? Yes. Is it faster? Maybe. Is it a clear win? No.
//
// Exp7 = 8-pixel AVX2 packed-DWORD SIMD variant
//        Exp7a = establish AVX2 baseline
//        Exp7b = gather/construction investigation
//              Exp7b-A: Temporary array + _mm256_load_si256(): Rejected after benchmarking.
//              Exp7b-B1: AVX2 gather via _mm256_i32gather_epi32(): Rejected after benchmarking.
//              Exp7b-B2: AVX2 gather + vector load: MASSIVE IMPROVEMENT.
//        Exp7c = 16-pixel batched-write/store-throughput variant
//
// Exp7d = 8-pixel AVX2 Adapt pseudo-SIMD to native SIMD (a.k.a. Exp5d to AVX)
// Exp8a = 16-pixel AVX2 Scalar Gather + Traditional Arithmetic (reference)
// Exp8b = 16-pixel AVX2 Gather + Vector Load + Traditional Arithmetic
// Exp8c = 16-pixel AVX2 Micro-optimization to Exp8b: remove an unnecessary redMask operation
//
// Exp10 = 32-pixel AVX512 Traditional SIMD Math Kernel
// Exp11 = 16-pixel AVX512 Adapted PackedDomain SIMD Math Kernel
//
// NOTE: The pixel number is always the OUTPUT or THROUGHPUT

/****************************************************************************
 *
 * BitCanvas16::DoDelta SIMD Experiments and Benchmark Notes
 * ==========================================================
 *
 * Motivation
 * ----------
 *
 * The goal of these experiments is to determine whether SIMD can
 * outperform the existing scalar implementation:
 *
 *     BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63()
 *
 * while remaining bit-for-bit equivalent to the baseline algorithm.
 *
 *
 * Benchmark Results
 * -----------------
 *
 * 10,000 iteration benchmark:
 *
 * Scalar reference implementations:
 *
 *     CPP Baseline        ~11.8 sec
 *     CPP Optimized       ~ 7.7 sec (pseudo-SIMD, Packed-Domain implementation from ~2001)
 *
 * SIMD experiments:
 *
 *     AVX2  Exp7b-B1      ~ 9.8 - 10.1 sec
 *     SSE2  Exp1          ~ 9.4 sec
 *     AVX2  Exp7b-A       ~ 6.2 sec
 *     SSE2  Exp4          ~ 5.3 sec
 *
 *     SSE2  Exp2          ~ 4.4 - 4.8 sec
 *     SSE2  Exp5b         ~ 4.3 - 4.4 sec
 *     SSE41 Exp5          ~ 4.0 - 4.6 sec
 *     SSE41 Exp6          ~ 3.9 - 4.1 sec
 *     AVX2  Exp7a         ~ 3.9 - 4.2 sec
 *
 * SIMD + Gatherer Experiments:
 *     AVX2  Exp7b-B2      ~ 2.4 sec
 *
 * 20,000 iteration benchmark:
 *
 * Scalar reference implementations:
 *
 *     CPP Baseline        ~23.6 - 25.4 sec
 *     CPP Green Corrected ~15.1 - 16.3 sec
 *     CPP Optimized       ~14.9 - 16.3 sec (pseudo-SIMD, Packed-Domain implementation from ~2001)
 *
 * SIMD experiments:
 *
 *     AVX2  Exp7b-B1      ~19.3 - 21.3 sec
 *     SSE2  Exp1          ~18.1 - 19.0 sec
 *     AVX2  Exp7b-A       ~12.2 - 13.3 sec
 *     SSE2  Exp4          ~ 9.4 -  9.8 sec
 *     SSE41 Exp5c         ~ 9.2 - 10.2 sec
 *     AVX2  Exp8a         ~ 9.2 -  9.6 sec (reference)
 *
 *     SSE2   Exp2          ~ 8.3 - 8.8 sec
 *     SSE2   Exp5b         ~ 8.3 - 8.8 sec
 *     SSE41  Exp6          ~ 7.6 - 8.4 sec
 *     SSE41  Exp5          ~ 7.5 - 8.1 sec
 *     AVX2   Exp7a         ~ 7.4 - 8.1 sec
 *     SSSE3  Exp5d_Mask    ~ 7.2 - 7.5 sec
 *     SSSE3  Exp5d_Shift   ~ 7.1 - 7.4 sec
 *
 * SIMD + Gatherer Experiments:
 *     AVX2   Exp7b-B2      ~ 4.7 - 5.3 sec
 *     AVX2   Exp7c         ~ 4.8 - 5.2 sec
 *     AVX2   Exp7d_Mask    ~ 4.3 - 4.6 sec
 *     AVX2   Exp7d_Shift   ~ 4.3 - 4.5 sec
 *     AVX2   Exp8b         ~ 4.1 - 4.4 sec
 *     AVX2   Exp8c         ~ 4.0 - 4.1 sec
 *     AVX512 Exp10a        ~ 4.0 - 4.2 sec
 *     AVX512 Exp11a_Mask   ~ 3.6 - 4.2 sec
 *     AVX512 Exp11a_Shift  ~ 3.6 - 4.1 sec
 *
 *
 * Experiment Summary
 * ------------------
 *
 * [HISTORICAL EXPERIMENTS]
 *
 * HistExp2000_BASELINE:
 *
 *     Intentionally, naively reading/writing 16bit pixel values
 *     to provide a baseline to measure experiments against.
 *
 * HistExp2000_A -- Wider pixel format:
 *
 *     Store RGB565 pixels using wider storage where each
 *     color channel occupied a full byte.
 *
 *     Motivation:
 *         Eliminate masking and shifting when accessing color channels.
 *
 *     Result:
 *         Significantly slower than BASELINE.
 *         Rejected after benchmarking.
 *
 *     Observation:
 *         Reduced arithmetic complexity did not offset the
 *         increased memory bandwidth requirements.
 *
 *     Lesson:
 *         Memory traffic was more expensive than the
 *         additional arithmetic.
 *
 * HistExp2000_B -- Separate Color Channel Buffers:
 *
 *     Store red, green, and blue channels in separate buffers.
 *
 *     Motivation:
 *         Eliminate channel extraction and simplify arithmetic.
 *
 *     Result
 *         Significantly slower than BASELINE.
 *         Rejected after benchmarking.
 *
 *     Observation:
 *         Each pixel required accessing multiple widely
 *         separated memory locations, degrading cache locality.
 *
 *     Lesson:
 *         Spatial locality is more important than simpler arithmetic.
 *
 * HistExp2000_C -- Packed-Domain DWORD Arithmetic ("pseudo-SIMD"):
 *
 *     Pack two RGB565 pixels into a DWORD and perform
 *     arithmetic on both simultaneously using carefully
 *     selected masks and shifts.
 *
 *     Motivation:
 *         Reduce memory access and improve throughput on
 *         non-SIMD hardware.
 *
 *     Result
 *         HUGE performance benefit.
 *         Approximately 35% faster than BASELINE.
 *         Became the basis for DoDelta_cpp_OPTIMIZED_WITH_DECAY_63();
 *         Achieved a larger improvement than any other
 *         16-bit experiment investigated around 2001.
 *
 *     Observation:
 *         Additional arithmetic was substantially cheaper
 *         than additional memory access.
 *
 *     Lesson:
 *         Recomputing values was often faster than loading
 *         pre-expanded data structures from memory.
 *
 *         This principle later translated surprisingly well
 *         to modern SIMD implementations (Exp5, Exp5b,
 *         Exp6, Exp7a, Exp7b-A, Exp7b-B1, and Exp7b-B2).
 *
 * Historical Theme:
 *
 *     Multiple investigations conducted over roughly
 *     25 years reached the same conclusion:
 *
 *         Memory movement is expensive.
 *         Arithmetic is cheap.
 *
 *     This theme repeatedly appeared despite major
 *     changes in processor architecture, SIMD
 *     capabilities, and implementation strategy.
 *
 *     Many successful Greenshift optimizations increase
 *     arithmetic work in order to reduce memory access,
 *     cache pressure, or memory bandwidth requirements.
 *
 *
 * [MODERN EXPERIMENTS]
 *
 * Exp1:
 *     Initial SSE2 implementation using temporary gather arrays.
 *
 * Exp2:
 *     Conventional SIMD approach.
 *
 *         Gather WORD pixels
 *         Expand RGB565 channels
 *         SIMD channel math
 *         Repack RGB565
 *
 * Exp2b:
 *     Direct SIMD transition-table load investigation (SKIPPED).
 *
 *    Motivation:
 *        Determine whether the Exp7b-B2 vectorized
 *        transition-table loading strategy could be
 *        backported to Exp2.
 *
 *    Observation:
 *        Assembly review revealed that the compiler
 *        already performs SIMD loading and SIMD
 *        arithmetic when constructing the p[] and p3[]
 *        offset arrays.
 *
 *        The remaining gather cost is dominated by the
 *        repeated movd/pinsrw sequences required to
 *        construct the a/b/c/d source vectors.
 *
 *    Result:
 *        Skipped.
 *
 *    Lesson:
 *        Unlike Exp7a/Exp7b-B1, transition-table
 *        construction does not appear to be the primary
 *        bottleneck in Exp2.
 *
 *        Any future improvement would likely need to
 *        reduce the cost of source-pixel gather
 *        construction rather than transition-table
 *        acquisition.
 *
 * Exp3:
 *     Skipped after disassembly review. The compiler had already
 *     optimized much of the intended work.
 *
 *     Observation:
 *         Exp7b-B2 demonstrated that memory acquisition
 *         deserved further investigation.
 *
 *         Although Exp3 would not have tested the same
 *         gather strategy ultimately used in Exp7b-B2,
 *         it likely would have pushed the investigation
 *         toward read minimization much earlier.
 *
 *         Upon further review, the originally proposed
 *         Exp3 approach appears unlikely to have produced
 *         the same improvement later observed in Exp7b-B2.
 *
 *         However, completing the experiment would have
 *         provided useful data and may have accelerated
 *         subsequent gather investigations.
 *
 *     Lesson:
 *         Compiler-generated code quality should not be
 *         confused with algorithmic optimality.
 *
 *         A compiler may produce excellent code for the
 *         algorithm provided, while a different memory
 *         access strategy still produces substantially
 *         better overall performance.
 *
 * Exp4:
 *     Reduced SIMD width from 8 output pixels to 4.
 *
 *     Result:
 *         Slower than Exp2.
 *
 * Exp5:
 *     Packed-Domain SIMD implementation.
 *
 *         Gather packed DWORD p1|p2
 *         Gather packed DWORD p3|p4
 *         Apply packed-domain arithmetic
 *         Store packed RGB565 results
 *
 *     This preserves the arithmetic structure used by
 *     DoDelta_cpp_OPTIMIZED_WITH_DECAY_63().
 *
 *     The packed-domain strategy originated around 2001 as a
 *     way to reduce memory access by performing pseudo-SIMD
 *     operations on two WORDs packed inside a DWORD.
 *
 *     Result:
 *         Comparable to Exp2.
 *         Consistently competitive with Exp2 and often benchmarks slightly faster.
 *
 * Exp5b:
 *     Revisit Experiment 5 (Packed-Domain SIMD implementation) using only SSE2 instructions.
 *
 *     Emulate the SSE41 instruction _mm_mullo_epi32() using an equivalent 32-bit SSE2 emulation sequence.
 *
 *     Result:
 *         Comparable to Exp2.
 *         Comparable to Exp5.
 *         Packed-Domain Arithmetic appears competitive even when restricted to SSE2 instructions.
 *
 * Exp5c:
 *     Direct SIMD transition-table load investigation (vectorized load).
 *
 *     Replace the scalar transition-table construction
 *     used by Exp5 with a direct SIMD load, inspired by
 *     the Exp7b-B2 gather strategy.
 *
 *     Motivation:
 *         Determine whether the dramatic improvement
 *         observed in Exp7b-B2 was primarily caused by
 *         direct SIMD loading of transition-table data.
 *
 *     Result:
 *         Significantly slower than Exp5.
 *         Vectorizing transition-table loads alone did not help Exp5.
 *
 *     Observation:
 *         Unlike Exp7b-B2, Exp5 lacks a hardware gather
 *         instruction. The SIMD-loaded transition-table
 *         values ultimately had to be extracted back into
 *         scalar registers before performing the existing
 *         source-pixel gather.
 *
 *         As a result, the direct SIMD load increased
 *         overhead rather than reducing it.
 *
 *     Lesson:
 *         The Exp7b-B2 improvement does not appear to
 *         transfer directly to SSE packed-domain gathers.
 *
 *         Further evidence suggests that the benefit may
 *         depend on AVX2 gather support, rather than
 *         arising solely from vectorized transition-table
 *         loading.
 *
 * Exp5d:
 *     Adapt pseudo-SIMD to native SIMD.
 *
 *         This adapted approach retains the original packed-domain
 *         algorithmic model while upgrading the scalar pseudo-SIMD
 *         sequences to simpler native SIMD operations via SSSE3.
 *
 *     Motivation:
 *         Arithmetic-only benchmarking suggested that
 *         Exp5 arithmetic was more expensive per output
 *         pixel than Exp2 arithmetic.
 *
 *     Result:
 *         Significantly faster than Exp5.
 *         Two variants, too close to call: Exp5d_Mask and Exp5d_Shift
 *
 *         Both Mask and Shift variants produced
 *         comparable results. No consistent winner
 *         was established.
 *
 *     Observation:
 *         The memory-access benefits of the packed-domain
 *         gather strategy can be retained while
 *         substantially simplifying the arithmetic stage.
 *
 *
 * Exp6:
 *     Batched-write variant of Exp5.
 *
 *     Exp5:
 *         Compute 4 output pixels
 *         Pack into RGB565
 *         Store 64 bits
 *
 *     Exp6:
 *         Compute 4 output pixels (result A)
 *         Compute 4 output pixels (result B)
 *         Combine with _mm_unpacklo_epi64()
 *         Store 128 bits
 *
 *     Result:
 *         Comparable performance to Exp5
 *         - Given the added complexity, and marginal if any benefit, it's not yet a viable contender.
 *         - Aligned writes didn't help: writes were already aligned
 *         - Batching did not provide a clear benefit.
 *         - Register pressure and spilling appeared to
 *           offset any potential gain.
 *         - Exp7c later revisited the same batching concept
 *           under AVX2 and produced more promising results.
 *         - Exp6b later revisited the register-pressure investigation
 *           using the simplified Exp5d arithmetic, with indeterminate results.
 *
 *
 * Exp6b:
 *     Batched-write variant of Exp5d.
 *
 *     Revisited the widened-store strategy using the
 *     simplified Exp5d arithmetic.
 *
 *     Result:
 *         Comparable performance to Exp5d.
 *         Successful experiment; Indeterminate results:
 *         - No clear winner was established between
 *           Exp5d and Exp6b.
 *         - No clear winner was established between
 *           Exp6b_Mask and Exp6b_Shift.
 *         - The arithmetic became lightweight enough that
 *           holding two results simultaneously no longer
 *           appears particularly stressful for the register
 *           allocator. Compared to Exp6:
 *             + Exp6b arithmetic is simpler.
 *             + Exp6b assembly is cleaner.
 *             + Exp6b keeps the first result resident in
 *               a SIMD register until the final combine/store.
 *             + Yet, reduced register pressure did not produce
 *               a clear performance gain over Exp5d.
 *
 *
 * Exp7a:
 *     AVX2 packed-DWORD SIMD implementation, using manual gather/construction,
 *     and AVX2 packed-domain arithmetic. Proof of concept to establish a
 *     baseline for the AVX2 investigations.
 *
 *     Preserves the Exp5 packed-domain arithmetic model while
 *     expanding SIMD width from 128-bit SSE registers to
 *     256-bit AVX2 registers.
 *
 *     Process 8 packed DWORD lanes simultaneously.
 *
 *     Result:
 *         Comparable performance to Exp2/Exp5/Exp5b/Exp6.
 *         - Viable contender given we think we can reduce gather/construction costs.
 *
 * Exp7b-A:
 *     Temporary array construction via _mm256_load_si256()
 *
 *     Intended to determine whether a simple memory-backed
 *     vector construction strategy could outperform the
 *     compiler-generated register construction sequence.
 *     (i.e. is the simple approach viable?)
 *
 *     Result:
 *         Catastrophically slower than Exp7a; Rejected after benchmarking.
 *         Additional memory traffic from temporary array construction
 *         substantially outweighed any benefit.
 *
 * Exp7b-B1:
 *     Build on Exp7a with AVX2 gather via _mm256_i32gather_epi32
 *     + scalar transition-table loads
 *
 *     Result:
 *         Catastrophically slower than Exp7a and Exp7b-A.
 *         Rejected after benchmarking.
 *
 *     Observation:
 *         AVX2 gather was not beneficial when the gather-index vector
 *         was constructed through scalar loads and temporary memory.
 *
 *         This result was later re-evaluated after Exp7b-B2
 *         dramatically improved performance by loading the
 *         transition-table indices directly into SIMD registers.
 *
 * Exp7b-B2:
 *     Build on Exp7a with AVX2 gather + vector transition-table load
 *     (and eliminate the 8 scalar loads, 8 scalar stores, 1 reload)
 *
 *     Directly load 8 transition-table DWORDs into a YMM register
 *     with a single instruction.
 *
 *     Result:
 *         ~2.4 sec -- Shockingly good.
 *
 *         First SIMD experiment to achieve a substantial
 *         improvement beyond the Exp2/Exp5 performance tier.
 *
 *         Approximately 40% faster than Exp7a and the
 *         first experiment to clearly separate itself
 *         from the traditional Exp2/Exp5 performance tier.
 *
 *    Observation:
 *         Subsequent investigation (Exp5c and Exp2b)
 *         suggests that vectorized transition-table
 *         loading alone is insufficient to explain the
 *         observed performance improvement.
 *
 *         The combination of vectorized transition-table
 *         loading and AVX2 gather support appears to be
 *         a more likely explanation.
 *
 * Exp7c
 *     Batched-write variant of Exp7b-B2.
 *
 *     Result:
 *         Preliminary measurements suggest a small but repeatable
 *         improvement over Exp7b-B2.
 *
 *         Assembly review showed no obvious vector register
 *         spilling despite the wider batched-write strategy.
 *
 *         Additional benchmarking is required to determine
 *         whether the observed benefit is statistically
 *         significant.
 *
 * Exp7d:
 *     Adapt pseudo-SIMD to native SIMD: port Exp5d to AVX2.
 *
 *         Combines Exp7b-B2 gather improvements with
 *         the adapted Exp5d arithmetic model.
 *
 *     Result:
 *         Consistently faster than Exp7b-B2.
 *         - Validates that the Exp5d arithmetic improvements
 *           translate successfully to AVX2.
 *         - No clear winner was established between
 *           Exp7d_Mask and Exp7d_Shift.
 *
 * Exp8a:
 *     AVX2 Scalar Gather with Traditional Arithmetic. (reference)
 *
 *     Result:
 *         Extremely slow compared to AVX gather variants.
 *
 * Exp8b:
 *     AVX2 Gather and Vector Load, with Traditional Arithmetic
 *
 *     Result:
 *         Consistently faster than Exp7d.
 *
 *     Conclusion:
 *         AVX2 gather can be successfully combined
 *         with the traditional arithmetic model.
 *
 *         This currently appears to be the fastest
 *         implementation investigated so far.
 *
 * Exp8c:
 *     Micro-optimization of Exp8b: remove unnecessary redMask operation
 *
 *     Result:
 *         Slightly faster than Exp8b.
 *
 * Exp10a:
 *     AVX512 Traditional SIMD Math Kernel
 *
 *     Result:
 *         Comparable to Exp8c.
 *         AVX-512 alone did not produce a clear gain.
 *
 *     Observation:
 *         - AVX-512 doubled the working set of live vectors.
 *         - Assembly review showed a similar temporary
 *           register spill/reload sequence to Exp8c.
 *
 * Exp11a:
 *     AVX512 Adapted PackedDomain SIMD Math Kernel
 *
 *     Result:
 *         Significant improvement over Exp10a, Exp8c,
 *         and Exp7d.
 *         We have a new front-runner.
 *         - No clear winner was established between
 *           Exp11a_Mask and Exp11a_Shift.
 *
 *     Observation:
 *         - The entire hot loop stays in registers.
 *         - The assembly is dramatically more direct than Exp10a.
 *         - Exp11a operates directly on the packed-domain
 *           representation and avoids construction of
 *           intermediate a/b/c/d vectors.
 *         - AVX512 appears to favor this approach more
 *           than AVX2.
 *         - Hypothesis: Adapted Arithmetic may scale better
 *           than Traditional Arithmetic as number of
 *           pixels increases with SIMD width.
 *           o Traditional arithmetic may scale linearly.
 *           o Adapted arithmetic may amortize setup costs
 *             better as SIMD width increases.
 *
 *
 * Key Findings
 * ------------
 *
 * - Exp2 and Exp5 achieve similar performance despite using
 *   fundamentally different approaches.
 *
 * - Exp2 performs conventional channel expansion, arithmetic,
 *   and repacking.
 *
 * - Exp5 preserves my original packed-DWORD arithmetic model
 *   strategy used in DoDelta_cpp_OPTIMIZED_WITH_DECAY_63, and
 *   applies it across SIMD lanes.
 *
 * - My original packed-DWORD optimization strategy translates
 *   surprisingly well to SIMD. My 25-year-old DWORD trick
 *   to do Packed Domain math still helps!
 *
 * - Early Exp5 measurements were misleading because the first
 *   implementation extracted and stored individual pixels.
 *
 * - Replacing the store path with:
 *
 *         _mm_packus_epi32()
 *         _mm_storel_epi64()
 *
 *   reduced instruction count substantially and improved
 *   performance.
 *
 * - The original packed-DWORD strategy remains competitive even
 *   when compared against a more conventional SIMD approach.
 *
 * - Gather/construction overhead proved to be a major
 *   performance cost, and reducing gather-index
 *   construction overhead yielded the largest SIMD
 *   performance improvement observed so far.
 *
 * - AVX2 arithmetic was validated and provided a
 *   foundation for subsequent gather/construction
 *   investigations.
 *
 * - Loading transition-table indices directly into SIMD registers
 *   via a single instruction dramatically improved performance.
 *     o Eliminating scalar construction and temporary memory
 *       traffic for gather indices provided a substantially
 *       larger benefit than expected.
 *     o The approach may be applicable to previous experiments.
 *
 * - AVX2 batched-write experiments (Exp7c) produced
 *   a small but potentially repeatable improvement
 *   over Exp7b-B2 without introducing obvious
 *   register spills.
 *
 *   Further benchmarking is required to determine
 *   whether the gain is significant.
 *
 * - Evidence suggests that Exp7b-B2's performance gain
 *   depends on the combination of direct SIMD
 *   transition-table loading and AVX2 gather support.
 *
 *   Neither technique alone reproduced the observed
 *   improvement.
 *
 * - The arithmetic model favored by the benchmark may
 *   change as SIMD width increases.
 *   AVX2 favored the Traditional Arithmetic model,
 *   while AVX512 currently favors the Adapted
 *   PackedDomain approach.
 *
 * - Arithmetic-only benchmark:
 *
 *   Exp2 arithmetic was significantly cheaper per
 *   output pixel than Exp5 packed-domain arithmetic
 *   when benchmarked in isolation.
 *
 *   Normalizing for output throughput suggests that
 *   the competitiveness of Exp5 is not primarily
 *   driven by arithmetic efficiency, but is instead
 *   likely attributable to reduced gather and
 *   memory-access costs.
 *
 *
 * Current Assessment
 * ------------------
 *
 * Exp2:
 *     - Best pure-SSE2 implementation.
 *     - Simpler and more conventional.
 *     - Generated assembly appears highly optimized.
 *     - Consistently performs well.
 *
 * Exp5d_Mask / Exp5d_Shift:
 *     - Best SSSE3 implementation.
 *     - Current SSE-family front-runner.
 *     - More complex, but fully upgrades the simulated
 *       pseudo-SIMD operations to native SIMD instructions.
 *     - First SSE-family experiment to clearly separate
 *       itself from the Exp2 / Exp5 performance tier.
 *     - Still trails the AVX2 performance tier.
 *
 * Exp7b-B2:
 *     - Best AVX Gather.
 *
 * Exp8c:
 *     - Current AVX2 front-runner.
 *     - Best AVX2 Arithmetic implementation.
 *
 * Exp11a_Mask / Exp11a_Shift:
 *     - Best overall implementation across all instruction sets.
 *     - Current AVX-512 front-runner.
 *
 *
 * Benchmark variance is currently large enough that no definitive
 * winner should be declared between:
 *     - Exp5d_Mask / Exp5d_Shift, or
 *     - Exp7d_Mask / Exp7d_Shift, or
 *     - Exp11a_Mask / Exp11a_Shift.
 *
 *
 * Future Investigation
 * --------------------
 *
 * - We avoided a multiply in `Exp100b_SSE2_MathKernel_WithCorrection16` and the PackedDomain Arithmetic is faster than the TradB Arithmetic.
 *   Might it be worth revisiting BitCanvas16 PackedDomain and see if skipping multiply is faster?
 * - Additional AVX512 gather investigations.
 * - Additional AVX512 store-throughput experiments.
 * - BitCanvas8 SIMD investigation.
 * - BitCanvas32 SIMD investigation.
 * - Consider investigating source-pixel gather
 *   construction costs in earlier experiments
 *   (esp Exp2, Can we reduce the cost of building a/b/c/d?).
 * - Run a long-duration benchmark to resolve any remaining close races.
 *
 ****************************************************************************/


// AI Assisted, baseline SSE2 implementation just to determine what we're working with.
void BitCanvas16::DoDelta_SSE2_experiment1(const PIXELMAP* lpTransitionTable)
{
	const dword_t bufferLength =
		m_dwBufferWidth * m_dwBufferHeight;

	const __m128i redMask =
		_mm_set1_epi16(_REDMASK16);

	const __m128i greenMask =
		_mm_set1_epi16(_GREENMASK16);

	const __m128i blueMask =
		_mm_set1_epi16(_BLUEMASK16);

	const __m128i decay63 =
		_mm_set1_epi16(63);

	const __m128i zero =
		_mm_setzero_si128();

	dword_t pixelOffset = 0;

	while (pixelOffset + 7 < bufferLength)
	{
		word_t src1[8];
		word_t src2[8];
		word_t src3[8];
		word_t src4[8];

		//
		// Scalar gather.
		//
		for (int i = 0; i < 8; ++i)
		{
			const dword_t pixel =
				lpTransitionTable[pixelOffset + i];

			const dword_t pixel3 =
				pixel + m_dwBufferWidth;

			src1[i] = m_pReadBuffer16[pixel];
			src2[i] = m_pReadBuffer16[pixel + 1];
			src3[i] = m_pReadBuffer16[pixel3];
			src4[i] = m_pReadBuffer16[pixel3 + 1];
		}

		const __m128i p1 =
			_mm_loadu_si128(
				reinterpret_cast<const __m128i*>(src1));

		const __m128i p2 =
			_mm_loadu_si128(
				reinterpret_cast<const __m128i*>(src2));

		const __m128i p3 =
			_mm_loadu_si128(
				reinterpret_cast<const __m128i*>(src3));

		const __m128i p4 =
			_mm_loadu_si128(
				reinterpret_cast<const __m128i*>(src4));

		//
		// Unpack R.
		//
		__m128i r =
			_mm_add_epi16(
				_mm_add_epi16(
					_mm_srli_epi16(
						_mm_and_si128(p1, redMask),
						REDSHIFT16),
					_mm_srli_epi16(
						_mm_and_si128(p2, redMask),
						REDSHIFT16)),
				_mm_add_epi16(
					_mm_srli_epi16(
						_mm_and_si128(p3, redMask),
						REDSHIFT16),
					_mm_srli_epi16(
						_mm_and_si128(p4, redMask),
						REDSHIFT16)));

		//
		// Unpack G.
		//
		__m128i g =
			_mm_add_epi16(
				_mm_add_epi16(
					_mm_srli_epi16(
						_mm_and_si128(p1, greenMask),
						GREENSHIFT16),
					_mm_srli_epi16(
						_mm_and_si128(p2, greenMask),
						GREENSHIFT16)),
				_mm_add_epi16(
					_mm_srli_epi16(
						_mm_and_si128(p3, greenMask),
						GREENSHIFT16),
					_mm_srli_epi16(
						_mm_and_si128(p4, greenMask),
						GREENSHIFT16)));

		//
		// Unpack B.
		//
		__m128i b =
			_mm_add_epi16(
				_mm_add_epi16(
					_mm_and_si128(p1, blueMask),
					_mm_and_si128(p2, blueMask)),
				_mm_add_epi16(
					_mm_and_si128(p3, blueMask),
					_mm_and_si128(p4, blueMask)));

		//
		// (sum * 63) >> 8
		//
		r = _mm_mullo_epi16(r, decay63);
		g = _mm_mullo_epi16(g, decay63);
		b = _mm_mullo_epi16(b, decay63);

		r = _mm_srli_epi16(r, 8);
		g = _mm_srli_epi16(g, 8);
		b = _mm_srli_epi16(b, 8);

		//
		// Repack RGB565.
		//
		r = _mm_slli_epi16(r, REDSHIFT16);
		g = _mm_slli_epi16(g, GREENSHIFT16);

		__m128i result =
			_mm_or_si128(
				_mm_or_si128(r, g),
				b);

		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer16[pixelOffset]),
			result);

		pixelOffset += 8;
	}

	//
	// Scalar tail.
	//
	while (pixelOffset < bufferLength)
	{
		const dword_t pixel =
			lpTransitionTable[pixelOffset];

		const dword_t pixel3 =
			pixel + m_dwBufferWidth;

		const word_t p1 =
			m_pReadBuffer16[pixel];

		const word_t p2 =
			m_pReadBuffer16[pixel + 1];

		const word_t p3 =
			m_pReadBuffer16[pixel3];

		const word_t p4 =
			m_pReadBuffer16[pixel3 + 1];

		m_pWriteBuffer16[pixelOffset] =
			RGB16(
				(((RFromRGB16(p1) +
					RFromRGB16(p2) +
					RFromRGB16(p3) +
					RFromRGB16(p4)) * 63) >> 8),
				(((GFromRGB16(p1) +
					GFromRGB16(p2) +
					GFromRGB16(p3) +
					GFromRGB16(p4)) * 63) >> 8),
				(((BFromRGB16(p1) +
					BFromRGB16(p2) +
					BFromRGB16(p3) +
					BFromRGB16(p4)) * 63) >> 8));

		++pixelOffset;
	}
}


// Traditional algorithm, faster than Exp5a_MathKernel (but Exp2 Gather is slower than Exp5a_Gather)
// Output is 128bits
static __forceinline __m128i Exp2a_SSE2_TraditionalMathKernel128(const __m128i a, const __m128i b, const __m128i c, const __m128i d)
{
	const __m128i redMask =
		_mm_set1_epi16(_REDMASK16);

	const __m128i greenMask =
		_mm_set1_epi16(_GREENMASK16);

	const __m128i blueMask =
		_mm_set1_epi16(_BLUEMASK16);

	const __m128i decay63 =
		_mm_set1_epi16(63);

	__m128i r =
		_mm_add_epi16(
			_mm_add_epi16(
				_mm_srli_epi16(
					_mm_and_si128(a, redMask),
					REDSHIFT16),
				_mm_srli_epi16(
					_mm_and_si128(b, redMask),
					REDSHIFT16)),
			_mm_add_epi16(
				_mm_srli_epi16(
					_mm_and_si128(c, redMask),
					REDSHIFT16),
				_mm_srli_epi16(
					_mm_and_si128(d, redMask),
					REDSHIFT16)));

	__m128i g =
		_mm_add_epi16(
			_mm_add_epi16(
				_mm_srli_epi16(
					_mm_and_si128(a, greenMask),
					GREENSHIFT16),
				_mm_srli_epi16(
					_mm_and_si128(b, greenMask),
					GREENSHIFT16)),
			_mm_add_epi16(
				_mm_srli_epi16(
					_mm_and_si128(c, greenMask),
					GREENSHIFT16),
				_mm_srli_epi16(
					_mm_and_si128(d, greenMask),
					GREENSHIFT16)));

	__m128i bl =
		_mm_add_epi16(
			_mm_add_epi16(
				_mm_and_si128(a, blueMask),
				_mm_and_si128(b, blueMask)),
			_mm_add_epi16(
				_mm_and_si128(c, blueMask),
				_mm_and_si128(d, blueMask)));

	r = _mm_srli_epi16(
		_mm_mullo_epi16(r, decay63),
		8);

	g = _mm_srli_epi16(
		_mm_mullo_epi16(g, decay63),
		8);

	bl = _mm_srli_epi16(
		_mm_mullo_epi16(bl, decay63),
		8);

	r = _mm_slli_epi16(r, REDSHIFT16);
	g = _mm_slli_epi16(g, GREENSHIFT16);

	const __m128i result =
		_mm_or_si128(
			_mm_or_si128(r, g),
			bl);

	return result;
}

// AI Assisted. Work in Progress. Attempting to improve upon Round1
// Remove temporary arrays
// Doubled the speed by avoiding memory access. Same lesson I learned long ago in
// DoDelta_cpp_OPTIMIZED_WITH_DECAY_63
void BitCanvas16::DoDelta_SSE2_experiment2(const PIXELMAP* lpTransitionTable)
{
	const dword_t bufferLength =
		m_dwBufferWidth * m_dwBufferHeight;

	dword_t destPixelOffset = 0;

	while (destPixelOffset + 7 < bufferLength)
	{
		dword_t p[8];
		dword_t p3[8];

		for (int i = 0; i < 8; ++i)
		{
			p[i] =
				lpTransitionTable[destPixelOffset + i];

			p3[i] =
				p[i] + m_dwBufferWidth;
		}

		const __m128i a =
			_mm_set_epi16(
				m_pReadBuffer16[p[7]],
				m_pReadBuffer16[p[6]],
				m_pReadBuffer16[p[5]],
				m_pReadBuffer16[p[4]],
				m_pReadBuffer16[p[3]],
				m_pReadBuffer16[p[2]],
				m_pReadBuffer16[p[1]],
				m_pReadBuffer16[p[0]]);

		const __m128i b =
			_mm_set_epi16(
				m_pReadBuffer16[p[7] + 1],
				m_pReadBuffer16[p[6] + 1],
				m_pReadBuffer16[p[5] + 1],
				m_pReadBuffer16[p[4] + 1],
				m_pReadBuffer16[p[3] + 1],
				m_pReadBuffer16[p[2] + 1],
				m_pReadBuffer16[p[1] + 1],
				m_pReadBuffer16[p[0] + 1]);

		const __m128i c =
			_mm_set_epi16(
				m_pReadBuffer16[p3[7]],
				m_pReadBuffer16[p3[6]],
				m_pReadBuffer16[p3[5]],
				m_pReadBuffer16[p3[4]],
				m_pReadBuffer16[p3[3]],
				m_pReadBuffer16[p3[2]],
				m_pReadBuffer16[p3[1]],
				m_pReadBuffer16[p3[0]]);

		const __m128i d =
			_mm_set_epi16(
				m_pReadBuffer16[p3[7] + 1],
				m_pReadBuffer16[p3[6] + 1],
				m_pReadBuffer16[p3[5] + 1],
				m_pReadBuffer16[p3[4] + 1],
				m_pReadBuffer16[p3[3] + 1],
				m_pReadBuffer16[p3[2] + 1],
				m_pReadBuffer16[p3[1] + 1],
				m_pReadBuffer16[p3[0] + 1]);

		const __m128i result = Exp2a_SSE2_TraditionalMathKernel128(a, b, c, d);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer16[destPixelOffset]),
			result);

		destPixelOffset += 8;
	}

	//
	// Scalar tail.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

__forceinline void BitCanvas16::Exp2_ScalarTail(const PIXELMAP* lpTransitionTable, dword_t& destPixelOffset)
{
	//
	// Existing scalar tail from Exp2.
	// NOTE: Probably need to add scalar tail handling for odd widths, simply because arbitrary widths are allowed
	// **OR** do I want to add a requirement/restriction enforcing even widths?
	// That is probably better, to enforce some constraints in the name of performance.
	//
	while (destPixelOffset < m_dwBufferLength)
	{
		const dword_t pixel =
			lpTransitionTable[destPixelOffset];

		const dword_t pixel3 =
			pixel + m_dwBufferWidth;

		const word_t p1 =
			m_pReadBuffer16[pixel];

		const word_t p2 =
			m_pReadBuffer16[pixel + 1];

		const word_t p3 =
			m_pReadBuffer16[pixel3];

		const word_t p4 =
			m_pReadBuffer16[pixel3 + 1];

		m_pWriteBuffer16[destPixelOffset] =
			RGB16(
				(((RFromRGB16(p1) +
					RFromRGB16(p2) +
					RFromRGB16(p3) +
					RFromRGB16(p4)) * 63) >> 8),
				(((GFromRGB16(p1) +
					GFromRGB16(p2) +
					GFromRGB16(p3) +
					GFromRGB16(p4)) * 63) >> 8),
				(((BFromRGB16(p1) +
					BFromRGB16(p2) +
					BFromRGB16(p3) +
					BFromRGB16(p4)) * 63) >> 8));

		++destPixelOffset;
	}
}


// AI Assisted. Work in Progress. Attempting to improve upon Round2
// Reduce the number of gathers. -- Parallelize reads by using DWORDs instead of multiple WORDs
// SKIPPED/ABANDONED this idea after further review. The optimizer already largely does what
// we were going to try to optimize, so it doesn't really make sense to explicitly test this
void BitCanvas16::DoDelta_SSE2_experiment3(const PIXELMAP* lpTransitionTable)
{
	DoDelta_SSE2_experiment2(lpTransitionTable);
}



// Experiment4 Idea(more interesting)
// Reduce SIMD width. -- Process only 4 output pixels per iteration.
// This is mostly an experiment to see whether the gather overhead dominates enough that fewer lanes helps.
// Honestly, I don't expect a huge win.
//
// NOTE: This turned out slightly slower than Experiment2, therefore,
// the hypothesis: "Maybe register pressure is hurting us." is false.
//
// Experiment4 answered the question cleanly: processing 8 outputs at a time is the better choice.
void BitCanvas16::DoDelta_SSE2_experiment4(const PIXELMAP* lpTransitionTable)
{
	const dword_t bufferLength =
		m_dwBufferWidth * m_dwBufferHeight;

	const __m128i redMask =
		_mm_set1_epi16(_REDMASK16);

	const __m128i greenMask =
		_mm_set1_epi16(_GREENMASK16);

	const __m128i blueMask =
		_mm_set1_epi16(_BLUEMASK16);

	const __m128i decay63 =
		_mm_set1_epi16(63);

	dword_t pixelOffset = 0;

	while (pixelOffset + 3 < bufferLength)
	{
		const dword_t p0 =
			lpTransitionTable[pixelOffset + 0];

		const dword_t p1 =
			lpTransitionTable[pixelOffset + 1];

		const dword_t p2 =
			lpTransitionTable[pixelOffset + 2];

		const dword_t p3 =
			lpTransitionTable[pixelOffset + 3];

		const dword_t q0 = p0 + m_dwBufferWidth;
		const dword_t q1 = p1 + m_dwBufferWidth;
		const dword_t q2 = p2 + m_dwBufferWidth;
		const dword_t q3 = p3 + m_dwBufferWidth;

		const __m128i a =
			_mm_set_epi16(
				0, 0, 0, 0,
				m_pReadBuffer16[p3],
				m_pReadBuffer16[p2],
				m_pReadBuffer16[p1],
				m_pReadBuffer16[p0]);

		const __m128i b =
			_mm_set_epi16(
				0, 0, 0, 0,
				m_pReadBuffer16[p3 + 1],
				m_pReadBuffer16[p2 + 1],
				m_pReadBuffer16[p1 + 1],
				m_pReadBuffer16[p0 + 1]);

		const __m128i c =
			_mm_set_epi16(
				0, 0, 0, 0,
				m_pReadBuffer16[q3],
				m_pReadBuffer16[q2],
				m_pReadBuffer16[q1],
				m_pReadBuffer16[q0]);

		const __m128i d =
			_mm_set_epi16(
				0, 0, 0, 0,
				m_pReadBuffer16[q3 + 1],
				m_pReadBuffer16[q2 + 1],
				m_pReadBuffer16[q1 + 1],
				m_pReadBuffer16[q0 + 1]);

		const __m128i result = Exp2a_SSE2_TraditionalMathKernel128(a, b, c, d);

		// NOTE: Yes, we're only using 64bits of the result,
		// that's because we know the other bits are zero.
		// The test was to see if gathering less helped?
		// This wouldn't test register pressure, and could only
		// be worse than Exp2 since we use the full MathKernel
		// to perform half the work. I'm not sure why I did this
		// experiment. Maybe thought the optimizer could be smart?
		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer16[pixelOffset]),
			result);

		pixelOffset += 4;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, pixelOffset);
}


// Output is 64 bits
__forceinline __m128i Exp5a_SSE41_PackedDomainMathKernel64(__m128i srcPixel12, __m128i srcPixel34)
{
	const __m128i redMask =
		_mm_set1_epi32(0xF800F800);

	const __m128i greenMask =
		_mm_set1_epi32(0x07E007E0);

	const __m128i blueMask =
		_mm_set1_epi32(0x001F001F);

	const __m128i decay63 =
		_mm_set1_epi32(63);

	//
	// RED
	//
	__m128i redLow =
		_mm_add_epi32(
			_mm_srli_epi32(
				_mm_and_si128(srcPixel12, redMask),
				2),
			_mm_srli_epi32(
				_mm_and_si128(srcPixel34, redMask),
				2)); // 		redLow = ((srcPixel12 & 0xF800F800) >> 2) + ((srcPixel34 & 0xF800F800) >> 2);


	__m128i redHi =
		_mm_srli_epi32(redLow, 16); // redHi = redLow >> 16;

	__m128i red =
		_mm_add_epi32(redLow, redHi); // destPixel = (((redLow + redHi) * 63) >> 6) & 0xF800;

	red =
		//_mm_mullo_epi16(red, decay63);     // likely needs work
		//_mm_mul_epu32(red, decay63); // SSE2 and a few other operations could emulate _mm_mullo_epi32 without requiring SSE4.1
		_mm_mullo_epi32(red, decay63); // Requires SSE4.1

	red =
		_mm_srli_epi32(red, 6);

	red =
		_mm_and_si128(
			red,
			_mm_set1_epi32(0x0000F800));

	//
	// GREEN
	//
	__m128i greenLow =
		_mm_add_epi32(
			_mm_and_si128(srcPixel12, greenMask),
			_mm_and_si128(srcPixel34, greenMask));

	__m128i greenHi =
		_mm_srli_epi32(greenLow, 16);

	__m128i green =
		_mm_add_epi32(greenLow, greenHi);

	green =
		//_mm_mullo_epi16(green, decay63);   // likely needs work
		//_mm_mul_epu32(green, decay63); // SSE2 and a few other operations could emulate _mm_mullo_epi32 without requiring SSE4.1
		_mm_mullo_epi32(green, decay63); // Requires SSE4.1

	green =
		_mm_srli_epi32(green, 8);

	green =
		_mm_and_si128(
			green,
			_mm_set1_epi32(0x000007E0));

	//
	// BLUE
	//
	__m128i blueLow =
		_mm_add_epi32(
			_mm_and_si128(srcPixel12, blueMask),
			_mm_and_si128(srcPixel34, blueMask));

	__m128i blueHi =
		_mm_srli_epi32(blueLow, 16);

	__m128i blue =
		_mm_add_epi32(blueLow, blueHi);

	blue =
		//_mm_mullo_epi16(blue, decay63);    // likely needs work
		//_mm_mul_epu32(blue, decay63); // SSE2 and a few other operations could emulate _mm_mullo_epi32 without requiring SSE4.1
		_mm_mullo_epi32(blue, decay63); // Requires SSE4.1

	blue =
		_mm_srli_epi32(blue, 8);

	blue =
		_mm_and_si128(
			blue,
			_mm_set1_epi32(0x0000001F));

	//
	// Pack final RGB565 values.
	//
	__m128i result =
		_mm_or_si128(
			_mm_or_si128(red, green),
			blue);

	__m128i packed16Result =
		_mm_packus_epi32(result, _mm_setzero_si128());

	return packed16Result;
}

// Output is 64bits
__forceinline __m128i Exp5b_SSE2_MathKernel64(__m128i srcPixel12, __m128i srcPixel34)
{
	const __m128i redMask =
		_mm_set1_epi32(0xF800F800);

	const __m128i greenMask =
		_mm_set1_epi32(0x07E007E0);

	const __m128i blueMask =
		_mm_set1_epi32(0x001F001F);

	const __m128i decay63 =
		_mm_set1_epi32(63);

	//
	// RED
	//
	__m128i redLow =
		_mm_add_epi32(
			_mm_srli_epi32(
				_mm_and_si128(srcPixel12, redMask),
				2),
			_mm_srli_epi32(
				_mm_and_si128(srcPixel34, redMask),
				2)); // 		redLow = ((srcPixel12 & 0xF800F800) >> 2) + ((srcPixel34 & 0xF800F800) >> 2);


	__m128i redHi =
		_mm_srli_epi32(redLow, 16); // redHi = redLow >> 16;

	__m128i red =
		_mm_add_epi32(redLow, redHi); // destPixel = (((redLow + redHi) * 63) >> 6) & 0xF800;

	red =
		mullo_epi32_emulated_sse2(red, decay63); // SSE2; _mm_mul_epu32 and a few other operations could emulate _mm_mullo_epi32 without requiring SSE4.1

	red =
		_mm_srli_epi32(red, 6);

	red =
		_mm_and_si128(
			red,
			_mm_set1_epi32(0x0000F800));

	//
	// GREEN
	//
	__m128i greenLow =
		_mm_add_epi32(
			_mm_and_si128(srcPixel12, greenMask),
			_mm_and_si128(srcPixel34, greenMask));

	__m128i greenHi =
		_mm_srli_epi32(greenLow, 16);

	__m128i green =
		_mm_add_epi32(greenLow, greenHi);

	green =
		mullo_epi32_emulated_sse2(green, decay63); // SSE2; _mm_mul_epu32 and a few other operations could emulate _mm_mullo_epi32 without requiring SSE4.1

	green =
		_mm_srli_epi32(green, 8);

	green =
		_mm_and_si128(
			green,
			_mm_set1_epi32(0x000007E0));

	//
	// BLUE
	//
	__m128i blueLow =
		_mm_add_epi32(
			_mm_and_si128(srcPixel12, blueMask),
			_mm_and_si128(srcPixel34, blueMask));

	__m128i blueHi =
		_mm_srli_epi32(blueLow, 16);

	__m128i blue =
		_mm_add_epi32(blueLow, blueHi);

	blue =
		mullo_epi32_emulated_sse2(blue, decay63); // SSE2; _mm_mul_epu32 and a few other operations could emulate _mm_mullo_epi32 without requiring SSE4.1

	blue =
		_mm_srli_epi32(blue, 8);

	blue =
		_mm_and_si128(
			blue,
			_mm_set1_epi32(0x0000001F));

	//
	// Pack final RGB565 values.
	//
	__m128i result =
		_mm_or_si128(
			_mm_or_si128(red, green),
			blue);

	__m128i packed16Result =
		_mm_packus_epi32(result, _mm_setzero_si128());

	return packed16Result;
}


/*********************************************************************
* @brief Adapt pseudo-SIMD to native SIMD, using simpler full native SIMD SSSE3 instructions.
*
* Adapt the pseudo-SIMD (scalar operations simulating SIMD within 32bit lanes) directly to full native SIMD for all operations.
*
* At the end of the arithmetic for each color, we need to ensure to remove any extraneous bits. This can be accomplished through a _bitmask_, or one extra _shift_ operation.
*
* This variant uses a standard Mask operation to clear bits after the arithmetic operations.
*
* @returns Output is 64 bits
**/
__forceinline __m128i Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Mask(__m128i srcPixel12, __m128i srcPixel34)
{
	const __m128i greenMask = _mm_set1_epi16(GREENMASK16);
	const __m128i blueMask = _mm_set1_epi16(BLUEMASK16);

	const __m128i _redMask = _mm_set1_epi16(_REDMASK16);
	const __m128i _greenMask = _mm_set1_epi16(_GREENMASK16);

	const __m128i decay63 = _mm_set1_epi16(63);



	// RED
	// Shift by REDSHIFT16
	///////////// Mask by REDMASK16 (not necessary)
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by REDSHIFT16 (or:)
	// Shift L by REDSHIFT16-8
	// Mask by _REDMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// GREEN
	// Shift by GREENSHIFT16
	// Mask by GREENMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by GREENSHIFT16 (or:)
	// Shift R by 8-GREENSHIFT16
	// Mask by _GREENMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// BLUE
	////////// Shift by BLUESHIFT16 (not necessary)
	// Mask by BLUEMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	// Shift R by 6+2 (divide by 4 and 64)
	/////////// Mask by _BLUEMASK16 (not necessary)

	//
	// RED
	//
	__m128i red12 = _mm_srli_epi16(srcPixel12, REDSHIFT16);
	__m128i red34 = _mm_srli_epi16(srcPixel34, REDSHIFT16);
	__m128i red13_24 = _mm_add_epi16(red12, red34);
	__m128i red1234 = _mm_hadd_epi16(red13_24, red13_24); // Requires SSSE3
	__m128i red = _mm_mullo_epi16(red1234, decay63); // Requires SSE2
	red = _mm_slli_epi16(red, REDSHIFT16 - 8);
	red = _mm_and_si128(red, _redMask);
	//red = _mm_srli_epi16(red, 8);
	//red = _mm_slli_epi16(red, REDSHIFT16);

	//
	// GREEN
	//
	__m128i green12 = _mm_srli_epi16(srcPixel12, GREENSHIFT16);
	green12 = _mm_and_si128(green12, greenMask);
	__m128i green34 = _mm_srli_epi16(srcPixel34, GREENSHIFT16);
	green34 = _mm_and_si128(green34, greenMask);
	__m128i green13_24 = _mm_add_epi16(green12, green34);
	__m128i green1234 = _mm_hadd_epi16(green13_24, green13_24); // Requires SSSE3
	__m128i green = _mm_mullo_epi16(green1234, decay63); // Requires SSE2
	green = _mm_srli_epi16(green, 8 - GREENSHIFT16);
	green = _mm_and_si128(green, _greenMask);
	//green = _mm_srli_epi16(green, 8);
	//green = _mm_slli_epi16(green, GREENSHIFT16);

	//
	// BLUE
	//
	__m128i blue12 = _mm_and_si128(srcPixel12, blueMask);
	__m128i blue34 = _mm_and_si128(srcPixel34, blueMask);
	__m128i blue13_24 = _mm_add_epi16(blue12, blue34);
	__m128i blue1234 = _mm_hadd_epi16(blue13_24, blue13_24); // Requires SSSE3
	__m128i blue = _mm_mullo_epi16(blue1234, decay63); // Requires SSE2
	blue = _mm_srli_epi16(blue, 8);

	//
	// Pack final RGB565 values.
	//
	__m128i result =
		_mm_or_si128(
			_mm_or_si128(red, green),
			blue);

	return result;
}


/*********************************************************************
* @brief Adapt pseudo-SIMD to native SIMD, using simpler full native SIMD SSSE3 instructions.
*
* Adapt the pseudo-SIMD (scalar operations simulating SIMD within 32bit lanes) directly to full native SIMD for all operations.
*
* At the end of the arithmetic for each color, we need to ensure to remove any extraneous bits. This can be accomplished through a _bitmask_, or one extra _shift_ operation.
*
* This variant Shifts 1 extra time instead of masking to clear bits after the arithmetic operations.
*
* This appears to do less work than the Mask variant, but performance is so similar, it's unclear if either variant has an advantage.
*
* @returns Output is 64 bits
**/
__forceinline __m128i Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Shift(__m128i srcPixel12, __m128i srcPixel34)
{
	const __m128i greenMask = _mm_set1_epi16(GREENMASK16);
	const __m128i blueMask = _mm_set1_epi16(BLUEMASK16);
	const __m128i decay63 = _mm_set1_epi16(63);



	// RED
	// Shift by REDSHIFT16
	///////////// Mask by REDMASK16 (not necessary)
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by REDSHIFT16 (or:)
	// Shift L by REDSHIFT16-8
	// Mask by _REDMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// GREEN
	// Shift by GREENSHIFT16
	// Mask by GREENMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by GREENSHIFT16 (or:)
	// Shift L by GREENSHIFT16-8
	// Mask by _GREENMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// BLUE
	////////// Shift by BLUESHIFT16 (not necessary)
	// Mask by BLUEMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	// Shift R by 6+2 (divide by 4 and 64)
	/////////// Mask by _BLUEMASK16 (not necessary)

	//
	// RED
	//
	__m128i red12 = _mm_srli_epi16(srcPixel12, REDSHIFT16);
	__m128i red34 = _mm_srli_epi16(srcPixel34, REDSHIFT16);
	__m128i red13_24 = _mm_add_epi16(red12, red34);
	__m128i red1234 = _mm_hadd_epi16(red13_24, red13_24); // Requires SSSE3
	__m128i red = _mm_mullo_epi16(red1234, decay63); // Requires SSE2
	//red = _mm_slli_epi16(red, REDSHIFT16 - 8);
	//red = _mm_and_si128(red, _redMask);
	red = _mm_srli_epi16(red, 8);
	red = _mm_slli_epi16(red, REDSHIFT16);

	//
	// GREEN
	//
	__m128i green12 = _mm_srli_epi16(srcPixel12, GREENSHIFT16);
	green12 = _mm_and_si128(green12, greenMask);
	__m128i green34 = _mm_srli_epi16(srcPixel34, GREENSHIFT16);
	green34 = _mm_and_si128(green34, greenMask);
	__m128i green13_24 = _mm_add_epi16(green12, green34);
	__m128i green1234 = _mm_hadd_epi16(green13_24, green13_24); // Requires SSSE3
	__m128i green = _mm_mullo_epi16(green1234, decay63); // Requires SSE2
	//green = _mm_srli_epi16(green, 8 - GREENSHIFT16);
	//green = _mm_and_si128(green, _greenMask);
	green = _mm_srli_epi16(green, 8);
	green = _mm_slli_epi16(green, GREENSHIFT16);

	//
	// BLUE
	//
	__m128i blue12 = _mm_and_si128(srcPixel12, blueMask);
	__m128i blue34 = _mm_and_si128(srcPixel34, blueMask);
	__m128i blue13_24 = _mm_add_epi16(blue12, blue34);
	__m128i blue1234 = _mm_hadd_epi16(blue13_24, blue13_24); // Requires SSSE3
	__m128i blue = _mm_mullo_epi16(blue1234, decay63); // Requires SSE2
	blue = _mm_srli_epi16(blue, 8);

	//
	// Pack final RGB565 values.
	//
	__m128i result =
		_mm_or_si128(
			_mm_or_si128(red, green),
			blue);

	return result;
}

// Experiment5(the one I'm most curious about)
// Use my old DWORD trick inside SSE2.
// Take my existing winner: DoDelta_cpp_OPTIMIZED_WITH_DECAY_63
// the old DWORD - packed pseudo - SIMD implementation.
//
// Exp5 may end up looking very different from Exp1/Exp2/Exp4, because it may avoid a lot of the unpacking that those versions still perform.
//
// Packed-Domain Exp5 code
//

/****************************************************************************
 * @brief SIMD implementation of my original packed-DWORD optimization.
 *
 * Experiment5 preserves the Packed-Domain arithmetic structure used by
 * DoDelta_cpp_OPTIMIZED_WITH_DECAY_63 and applies it across SIMD lanes.
 *
 * Unlike Exp2, which expands RGB565 pixels into separate color channels,
 * Exp5 keeps pixel pairs packed inside DWORDs and performs the original
 * packed-domain arithmetic using SIMD operations.
 *
 * Comparison:
 *
 *     Exp2:
 *         Gather WORD pixels
 *         Expand RGB565 channels
 *         SIMD channel math
 *         Repack RGB565
 *
 *     Exp5:
 *         Gather packed DWORD p1|p2
 *         Gather packed DWORD p3|p4
 *         Apply my old packed-domain algorithm across multiple DWORD lanes at once
 *         Store packed RGB565 result
 *
 * IMPORTANT:
 *
 * Exp5 depends on 32-bit multiplication semantics.
 *
 * Using _mm_mullo_epi16() produces incorrect RED and GREEN channel
 * calculations because the packed-domain arithmetic operates on
 * DWORD lanes.
 *
 * This implementation therefore requires _mm_mullo_epi32()
 * (SSE4.1) or an equivalent 32-bit SSE2 emulation sequence.
 ****************************************************************************/
void BitCanvas16::DoDelta_SSE41_experiment5(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 3 < m_dwBufferLength)
	{
		__m128i packed16Result = ComputeExp5_PackedDomainResult(lpTransitionTable, destPixelOffset);

		_mm_storel_epi64(
			(__m128i*)& m_pWriteBuffer16[destPixelOffset],
			packed16Result);

		destPixelOffset += 4;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

// vectorized transition-table load
void BitCanvas16::DoDelta_SSE41_experiment5c(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 4 packed DWORD lanes
	//
	while (destPixelOffset + 3 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m128i packedDomainPixel12Lanes =
			Exp5c_GatherPackedDomainVector128(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m128i packedDomainPixel34Lanes =
			Exp5c_GatherPackedDomainVector128(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp5a_SSE41_PackedDomainMathKernel64(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_storel_epi64(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 4;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Exp5 algorithm with Gather + Algorithm combined
__forceinline __m128i BitCanvas16::ComputeExp5_PackedDomainResult(
	const PIXELMAP* lpTransitionTable,
	dword_t destPixelOffset)
{
	//
	// Gather packed p1|p2 DWORDs.
	//
	__m128i src12 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, false /*gatherBottomRow*/);

	//
	// Gather packed p3|p4 DWORDs.
	//
	__m128i src34 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, true /*gatherBottomRow*/);

	__m128i packed16Result = Exp5a_SSE41_PackedDomainMathKernel64(src12, src34);

	return packed16Result;
}

// Scalar transition-table load: Faster than Exp5c vectorized
__forceinline __m128i BitCanvas16::Exp5a_GatherPackedDomainScalar128(const PIXELMAP* lpTransitionTable, const dword_t destPixelOffset, bool gatherBottomRow)
{
	const dword_t rowOffset = gatherBottomRow ? m_dwBufferWidth : 0;
	dword_t s0 = lpTransitionTable[destPixelOffset + 0] + rowOffset;
	dword_t s1 = lpTransitionTable[destPixelOffset + 1] + rowOffset;
	dword_t s2 = lpTransitionTable[destPixelOffset + 2] + rowOffset;
	dword_t s3 = lpTransitionTable[destPixelOffset + 3] + rowOffset;

	//
	// Gather packed pA|pB DWORDs.
	//
	__m128i src =
		_mm_set_epi32(
			*(dword_t*)&m_pReadBuffer16[s3],
			*(dword_t*)&m_pReadBuffer16[s2],
			*(dword_t*)&m_pReadBuffer16[s1],
			*(dword_t*)&m_pReadBuffer16[s0]);

	return src;
}

/****************************************************************************
 * @brief Emulates _mm_mullo_epi32 using only SSE2 instructions.
 *
 * SSE2 provides _mm_mul_epu32(), but it only multiplies the even-numbered
 * 32-bit lanes (0 and 2), producing 64-bit results.
 *
 * This routine performs two _mm_mul_epu32() operations to compute both
 * the even and odd lane products, extracts the low 32 bits from each
 * 64-bit result, and restores the original lane ordering.
 *
 * Equivalent to:
 *
 *     _mm_mullo_epi32(a, b)
 *
 * but does not require SSE4.1 support.
 *
 * Used by SSE2 variants of packed-DWORD SIMD experiments.
 ****************************************************************************/
static __forceinline __m128i mullo_epi32_emulated_sse2(__m128i a, __m128i b)
{
	// Multiply lanes 0 and 2.
	__m128i even = _mm_mul_epu32(a, b);

	// Shift lanes 1 and 3 into positions 0 and 2, then multiply them.
	__m128i odd = _mm_mul_epu32(_mm_srli_si128(a, 4),
		_mm_srli_si128(b, 4));

	// Keep the low 32 bits of each 64-bit product.
	even = _mm_shuffle_epi32(even, _MM_SHUFFLE(2, 0, 2, 0));
	odd = _mm_shuffle_epi32(odd, _MM_SHUFFLE(2, 0, 2, 0));

	// Interleave to restore lane order: 0, 1, 2, 3.
	return _mm_unpacklo_epi32(even, odd);
}

//
// Experiment 5B
//
// Revisit Experiment 5 using only SSE2 instructions.
//
// The original packed-domain SIMD implementation ultimately
// required _mm_mullo_epi32() (SSE4.1) for correct packed DWORD
// arithmetic. This variant investigates whether equivalent
// behavior can be achieved efficiently using SSE2-only
// instruction sequences.
//
void BitCanvas16::DoDelta_SSE2_experiment5b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 3 < m_dwBufferLength)
	{
		//
		// Gather packed p1|p2 DWORDs.
		//
		__m128i src12 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, false /*gatherBottomRow*/);

		//
		// Gather packed p3|p4 DWORDs.
		//
		__m128i src34 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, true /*gatherBottomRow*/);

		__m128i packed16Result = Exp5b_SSE2_MathKernel64(src12, src34);

		_mm_storel_epi64(
			(__m128i*) & m_pWriteBuffer16[destPixelOffset],
			packed16Result);

		destPixelOffset += 4;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Vectorized transition-table load: Slower than Exp5a_GatherPackedDomainScalar128
__forceinline __m128i BitCanvas16::Exp5c_GatherPackedDomainVector128(const PIXELMAP* lpTransitionTable, const dword_t destPixelOffset, bool gatherBottomRow)
{
	//
	// First stage:
	// Load 4 transition-table DWORDs directly into an XMM register.
	//
	__m128i pixelOffsets =
		_mm_load_si128(
			reinterpret_cast<const __m128i*>(
				&lpTransitionTable[destPixelOffset]));

	//
	// Optional second row adjustment.
	//
	if (gatherBottomRow)
	{
		pixelOffsets =
			_mm_add_epi32(
				pixelOffsets,
				_mm_set1_epi32(m_dwBufferWidth));
	}

	//
	// Extract lanes for existing scalar gather.
	//
	const dword_t s0 =
		static_cast<dword_t>(
			_mm_cvtsi128_si32(pixelOffsets));

	const dword_t s1 =
		static_cast<dword_t>(
			_mm_cvtsi128_si32(
				_mm_srli_si128(pixelOffsets, 4)));

	const dword_t s2 =
		static_cast<dword_t>(
			_mm_cvtsi128_si32(
				_mm_srli_si128(pixelOffsets, 8)));

	const dword_t s3 =
		static_cast<dword_t>(
			_mm_cvtsi128_si32(
				_mm_srli_si128(pixelOffsets, 12)));

	//
	// Existing packed-domain gather.
	//
	return _mm_set_epi32(
		*(const dword_t*)&m_pReadBuffer16[s3],
		*(const dword_t*)&m_pReadBuffer16[s2],
		*(const dword_t*)&m_pReadBuffer16[s1],
		*(const dword_t*)&m_pReadBuffer16[s0]);
}

/****************************************************************************
 * @brief SIMD implementation of my original packed-DWORD optimization.
 *
 * Experiment5d updates the Packed-Domain arithmetic structure used by
 * DoDelta_cpp_OPTIMIZED_WITH_DECAY_63 and applies it across SIMD lanes.
 *
 * Unlike Exp2, which expands RGB565 pixels into separate color channels,
 * Exp5 keeps pixel pairs packed inside DWORDs and performs the original
 * packed-domain arithmetic using SIMD operations.
 *
 * Comparison:
 *
 *     Exp2:
 *         Gather WORD pixels
 *         Expand RGB565 channels
 *         SIMD channel math
 *         Repack RGB565
 *
 *     Exp5b:
 *         Gather packed DWORD p1|p2
 *         Gather packed DWORD p3|p4
 *         Apply a modified version of my packed-domain algorithm,
 *           updated to make use of SSSE3 instructions.
 *         Store packed RGB565 result
 *
 * IMPORTANT:
 *
 * This implementation requires SSSE3 for horizontal add: _mm_hadd_epi16()
 *
 ****************************************************************************/
void BitCanvas16::DoDelta_SSSE3_experiment5d_Shift(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 4 packed DWORD lanes
	//
	while (destPixelOffset + 3 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m128i packedDomainPixel12Lanes =
			Exp5a_GatherPackedDomainScalar128(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m128i packedDomainPixel34Lanes =
			Exp5a_GatherPackedDomainScalar128(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Shift(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_storel_epi64(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 4;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Variation of the DoDelta_SSSE3_experiment5d algorithm, using more straightforward bitmasks
// Performs slightly more work, seems marginally slower, but could be noise.
// On par with DoDelta_SSSE3_experiment5d_Shift for performance, as both outperform DoDelta_SSE41_experiment5
void BitCanvas16::DoDelta_SSSE3_experiment5d_Mask(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 4 packed DWORD lanes
	//
	while (destPixelOffset + 3 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m128i packedDomainPixel12Lanes =
			Exp5a_GatherPackedDomainScalar128(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m128i packedDomainPixel34Lanes =
			Exp5a_GatherPackedDomainScalar128(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Mask(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_storel_epi64(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 4;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}


/****************************************************************************
 * @brief Exp5 with batched writes.
 *
 * Exp6 is a follow-on experiment to Exp5. The packed-DWORD arithmetic
 * and SIMD math are identical; the only goal is to reduce store traffic.
 *
 * Exp5:
 *
 *     Compute 4 output pixels
 *     _mm_packus_epi32()
 *     _mm_storel_epi64()      // 8-byte store
 *
 * Exp6:
 *
 *     Compute 4 output pixels (result A)
 *     Compute 4 output pixels (result B)
 *     _mm_unpacklo_epi64()
 *     _mm_store_si128()       // 16-byte store
 *
 * The intention is to batch two Exp5 results together and perform a
 * single 128-bit write:
 *
 *     [p0 p1 p2 p3]
 *     [p4 p5 p6 p7]
 *
 * becomes:
 *
 *     [p0 p1 p2 p3 p4 p5 p6 p7]
 *
 * and is stored with one SIMD write.
 *
 * Results:
 *
 *     Exp5: ~3.9 - 4.3 sec
 *     Exp6: ~3.9 - 4.1 sec
 *
 * Observations:
 *
 * - Exp6 validates correctly.
 *
 * - Exp6 does not regress despite doubling the effective batch size.
 *
 * - Assembly inspection shows that the compiler introduces at least one
 *   XMM spill/reload pair while attempting to keep intermediate results
 *   alive across the second computation.
 *
 * - Benchmark improvements are therefore smaller than originally hoped.
 *
 * Current Assessment:
 *
 * - The wider write strategy appears viable.
 *
 * - Performance gains are currently modest because some of the savings
 *   from eliminating a store are offset by additional register pressure.
 *
 * - Future work should investigate whether the spill can be eliminated
 *   without increasing overall complexity.
 *
 * - This investigation is now on hold while I investigate AVX gather enhancements.
 *
 * - If future AVX/AVX2 experiments fail to produce meaningful gains,
 *   this implementation may be worth revisiting.
 *
 * - Exp6 is retained as a work-in-progress and a reference point for
 *   future experimentation with spill elimination and wider SIMD paths.
 *
 * - A future 64-bit build would provide additional XMM registers
 *   (16 instead of 8), making spill elimination significantly more
 *   likely. This may allow the wider-store strategy to realize more
 *   of its intended benefit.
 *
 * - If we're clever, we might still be able to avoid the spill
 *   in the current 32-bit implementation. Paused while investigating AVX.
 ****************************************************************************/
void BitCanvas16::DoDelta_SSE41_experiment6(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		__m128i resultA =
			ComputeExp5_PackedDomainResult(
				lpTransitionTable,
				destPixelOffset);

		__m128i resultB =
			ComputeExp5_PackedDomainResult(
				lpTransitionTable,
				destPixelOffset + 4);

		__m128i combined =
			_mm_unpacklo_epi64(
				resultA,
				resultB);

		_mm_store_si128(
			(__m128i*) & m_pWriteBuffer16[destPixelOffset],
			combined);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}


/****************************************************************************
 * @brief Exp5d_Mask with batched writes.
 *
 * Exp6b revisits the original Exp6 widened-store investigation using the
 * simplified Exp5d arithmetic model.
 *
 * Exp5d:
 *
 *     Compute 4 output pixels
 *     Pack RGB565 result
 *     _mm_storel_epi64()      // 8-byte store
 *
 * Exp6b:
 *
 *     Compute 4 output pixels (result A)
 *     Compute 4 output pixels (result B)
 *     _mm_unpacklo_epi64()
 *     _mm_store_si128()       // 16-byte store
 *
 * The goal remains identical to Exp6:
 *
 *     [p0 p1 p2 p3]
 *     [p4 p5 p6 p7]
 *
 * becomes:
 *
 *     [p0 p1 p2 p3 p4 p5 p6 p7]
 *
 * and is stored with a single SIMD write.
 *
 * Unlike Exp6, however, the arithmetic is based on Exp5d which
 * replaces several historical pseudo-SIMD sequences with native
 * SSSE3 operations. The intention is to reduce arithmetic
 * complexity and register pressure while preserving the existing
 * packed-domain gather strategy.
 *
 * Results:
 *
 *     Exp5d:  ~7.2 - 7.4 sec
 *     Exp6b:  ~7.1 sec (preliminary)
 *
 * Observations:
 *
 * - Exp6b validates correctly.
 *
 * - Preliminary benchmarking shows performance comparable
 *   to Exp5d, with a possible slight advantage.
 *
 * - Assembly inspection shows that the first packed result
 *   remains resident in SIMD registers until the final
 *   combine/store stage.
 *
 * - The arithmetic is substantially simpler than the
 *   original Exp6 implementation.
 *
 * - Holding two intermediate results simultaneously no
 *   longer appears particularly stressful for the register
 *   allocator.
 *
 * Current Assessment:
 *
 * - Exp6b demonstrates that the widened-store strategy
 *   remains viable when combined with the simplified
 *   Exp5d arithmetic model.
 *
 * - The implementation appears cleaner than the original
 *   Exp6 investigation and shows reduced apparent register
 *   pressure.
 *
 * - Any improvement over Exp5d currently appears modest.
 *
 * - Further investigation is deferred while higher-value
 *   AVX and gather-related investigations continue.
 *
 * - Long-duration benchmarking may be performed in the
 *   future to determine whether the observed advantage
 *   is statistically significant.
 ****************************************************************************/
void BitCanvas16::DoDelta_SSSE3_experiment6b_Mask(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather packed p1|p2 DWORDs.
		//
		__m128i src12 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, false /*gatherBottomRow*/);

		//
		// Gather packed p3|p4 DWORDs.
		//
		__m128i src34 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, true /*gatherBottomRow*/);

		__m128i resultA = Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Mask(src12, src34);

		//
		// Gather packed p1|p2 DWORDs.
		//
		__m128i src12_B = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset + 4, false /*gatherBottomRow*/);

		//
		// Gather packed p3|p4 DWORDs.
		//
		__m128i src34_B = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset + 4, true /*gatherBottomRow*/);

		__m128i resultB = Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Mask(src12_B, src34_B);

		__m128i combined =
			_mm_unpacklo_epi64(
				resultA,
				resultB);

		_mm_store_si128(
			(__m128i*) & m_pWriteBuffer16[destPixelOffset],
			combined);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

/****************************************************************************
 * @brief Exp5d_Shift with batched writes.
 *
 * Exp6b revisits the original Exp6 widened-store investigation using the
 * simplified Exp5d arithmetic model.
 *
 * The "Shift" variant uses potentially cheaper instructions to effectively
 * strip out the extraneous bits after the arithmetic
 ****************************************************************************/
void BitCanvas16::DoDelta_SSSE3_experiment6b_Shift(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather packed p1|p2 DWORDs.
		//
		__m128i src12 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, false /*gatherBottomRow*/);

		//
		// Gather packed p3|p4 DWORDs.
		//
		__m128i src34 = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset, true /*gatherBottomRow*/);

		__m128i resultA = Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Shift(src12, src34);

		//
		// Gather packed p1|p2 DWORDs.
		//
		__m128i src12_B = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset + 4, false /*gatherBottomRow*/);

		//
		// Gather packed p3|p4 DWORDs.
		//
		__m128i src34_B = Exp5a_GatherPackedDomainScalar128(lpTransitionTable, destPixelOffset + 4, true /*gatherBottomRow*/);

		__m128i resultB = Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Shift(src12_B, src34_B);

		__m128i combined =
			_mm_unpacklo_epi64(
				resultA,
				resultB);

		_mm_store_si128(
			(__m128i*) & m_pWriteBuffer16[destPixelOffset],
			combined);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}



/****************************************************************************
 * Exp7a Packed-Domain Manual Gather/Construction
 *
 * Constructs the Packed-Domain source vectors consumed by
 * Exp7a_AVX2_PackedDomainMathKernel128().
 *
 * Terminology:
 *
 *     Pixel12 = source pixels 1 and 2
 *     Pixel34 = source pixels 3 and 4
 *
 * These names originate from the original Packed-Domain algorithm,
 * where four source pixels are combined to produce a single
 * destination pixel.
 *
 * The AVX2 implementation processes eight destination pixels
 * simultaneously, so each returned vector contains eight SIMD
 * lanes worth of Pixel12 or Pixel34 values.
 *
 * Each 32-bit SIMD lane contains two RGB565 pixels:
 *
 *     [Pixel1][Pixel2] or [Pixel3][Pixel4]
 *
 * Example of Packed-Domain Lanes:
 *
 *     Lane0 = p0A|p0B
 *     Lane1 = p1A|p1B
 *     Lane2 = p2A|p2B
 *     Lane3 = p3A|p3B
 *     Lane4 = p4A|p4B
 *     Lane5 = p5A|p5B
 *     Lane6 = p6A|p6B
 *     Lane7 = p7A|p7B
 *
 * Relationship to the original algorithm:
 *
 *     packedDomainPixel12Lanes:
 *         lane0 = source pixels 1|2 (for destination pixel 0)
 *         lane1 = source pixels 1|2 (for destination pixel 1)
 *         ...
 *
 *     packedDomainPixel34Lanes:
 *         lane0 = source pixels 3|4 (for destination pixel 0)
 *         lane1 = source pixels 3|4 (for destination pixel 1)
 *         ...
 *
 * When gatherBottomRow == false:
 *
 *     Builds Packed-Domain Pixel12 lanes.
 *
 * When gatherBottomRow == true:
 *
 *     Builds Packed-Domain Pixel34 lanes by applying
 *     m_dwBufferWidth to the transition-table lookup result
 *     before loading pixels.
 *
 * NOTE:
 *
 *     This function performs gather/construction only.
 *
 *     It does not perform Packed-Domain arithmetic.
 *
 ****************************************************************************/
__forceinline __m256i
BitCanvas16::Exp7a_BuildPackedDomainVector256(
	const PIXELMAP* lpTransitionTable,
	const dword_t destPixelOffset,
	bool gatherBottomRow)
{
	const dword_t rowOffset = gatherBottomRow ? m_dwBufferWidth : 0;

	const dword_t s0 = lpTransitionTable[destPixelOffset + 0] + rowOffset;
	const dword_t s1 = lpTransitionTable[destPixelOffset + 1] + rowOffset;
	const dword_t s2 = lpTransitionTable[destPixelOffset + 2] + rowOffset;
	const dword_t s3 = lpTransitionTable[destPixelOffset + 3] + rowOffset;
	const dword_t s4 = lpTransitionTable[destPixelOffset + 4] + rowOffset;
	const dword_t s5 = lpTransitionTable[destPixelOffset + 5] + rowOffset;
	const dword_t s6 = lpTransitionTable[destPixelOffset + 6] + rowOffset;
	const dword_t s7 = lpTransitionTable[destPixelOffset + 7] + rowOffset;

	const uint32_t packedDomain0 = *((const uint32_t*)&m_pReadBuffer16[s0]);
	const uint32_t packedDomain1 = *((const uint32_t*)&m_pReadBuffer16[s1]);
	const uint32_t packedDomain2 = *((const uint32_t*)&m_pReadBuffer16[s2]);
	const uint32_t packedDomain3 = *((const uint32_t*)&m_pReadBuffer16[s3]);
	const uint32_t packedDomain4 = *((const uint32_t*)&m_pReadBuffer16[s4]);
	const uint32_t packedDomain5 = *((const uint32_t*)&m_pReadBuffer16[s5]);
	const uint32_t packedDomain6 = *((const uint32_t*)&m_pReadBuffer16[s6]);
	const uint32_t packedDomain7 = *((const uint32_t*)&m_pReadBuffer16[s7]);

	return _mm256_set_epi32(
		packedDomain7,
		packedDomain6,
		packedDomain5,
		packedDomain4,
		packedDomain3,
		packedDomain2,
		packedDomain1,
		packedDomain0);
}

// Exp7b-A: Temporary array + _mm256_load_si256(): Rejected after benchmarking. 3.8s -> 6.2s
__forceinline __m256i
BitCanvas16::Exp7b_A_BuildPackedDomainVector256(
	const PIXELMAP* lpTransitionTable,
	const dword_t destPixelOffset,
	bool gatherBottomRow)
{
	const dword_t rowOffset =
		gatherBottomRow ? m_dwBufferWidth : 0;

	alignas(32) uint32_t packedDomain[8];

	packedDomain[0] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 0]
					+ rowOffset]);

	packedDomain[1] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 1]
					+ rowOffset]);

	packedDomain[2] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 2]
					+ rowOffset]);

	packedDomain[3] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 3]
					+ rowOffset]);

	packedDomain[4] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 4]
					+ rowOffset]);

	packedDomain[5] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 5]
					+ rowOffset]);

	packedDomain[6] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 6]
					+ rowOffset]);

	packedDomain[7] =
		*((const uint32_t*)
			&m_pReadBuffer16[
				lpTransitionTable[destPixelOffset + 7]
					+ rowOffset]);

	return _mm256_load_si256(
		(const __m256i*)packedDomain);
}

/****************************************************************************
 * Exp7b-B1 Gather Construction
 *
 * Builds Packed-Domain source vectors using:
 *
 *     Scalar transition-table loads
 *     + AVX2 gather instructions.
 *
 * Intended primarily as a proof-of-concept investigation of
 * _mm256_i32gather_epi32().
 *
 ****************************************************************************/
__forceinline __m256i
BitCanvas16::Exp7b_B1_BuildPackedDomainVector256(
	const PIXELMAP* lpTransitionTable,
	const dword_t destPixelOffset,
	bool gatherBottomRow)
{
	const dword_t rowOffset =
		gatherBottomRow ? m_dwBufferWidth : 0;

	//
	// First stage:
	// Gather transition-table entries using scalar code.
	//
	alignas(32) int transitionOffsets[8] =
	{
		static_cast<int>(
			lpTransitionTable[destPixelOffset + 0] + rowOffset),

		static_cast<int>(
			lpTransitionTable[destPixelOffset + 1] + rowOffset),

		static_cast<int>(
			lpTransitionTable[destPixelOffset + 2] + rowOffset),

		static_cast<int>(
			lpTransitionTable[destPixelOffset + 3] + rowOffset),

		static_cast<int>(
			lpTransitionTable[destPixelOffset + 4] + rowOffset),

		static_cast<int>(
			lpTransitionTable[destPixelOffset + 5] + rowOffset),

		static_cast<int>(
			lpTransitionTable[destPixelOffset + 6] + rowOffset),

		static_cast<int>(
			lpTransitionTable[destPixelOffset + 7] + rowOffset)
	};

	//
	// Convert pixel indices to byte offsets.
	//
	__m256i byteOffsets =
		_mm256_load_si256(
			reinterpret_cast<const __m256i*>(
				transitionOffsets));

	// Multiply by 2. RGB565 Pixels are 2 bytes wide.
	byteOffsets =
		_mm256_slli_epi32(
			byteOffsets,
			1);      // sizeof(word_t)

	//
	// Second stage:
	// Gather packed DWORDs from the read buffer.
	//
	return _mm256_i32gather_epi32(
		reinterpret_cast<const int*>(
			m_pReadBuffer16),
		byteOffsets,
		1);
}

//Exp7b-B2: the real AVX2 gather investigation (vector transition table load)
// Load 8 transition-table DWORDs into a YMM register with a single instruction.
/****************************************************************************
 * Exp7b-B2 Gather Construction
 *
 * Builds Packed-Domain source vectors using:
 *
 *     Direct 256-bit transition-table loads
 *     + AVX2 gather instructions.
 *
 * Unlike Exp7b-B1, the gather-index vector is loaded directly
 * from the transition table rather than being constructed from
 * individual scalar loads.
 *
 ****************************************************************************/
__forceinline __m256i
BitCanvas16::Exp7b_B2_BuildPackedDomainVector256(
	const PIXELMAP* lpTransitionTable,
	const dword_t destPixelOffset,
	bool gatherBottomRow)
{
	//
	// First stage:
	// Gather transition-table entries using vector code.
	//
	__m256i byteOffsets =
		_mm256_load_si256(
			reinterpret_cast<const __m256i*>(
				&lpTransitionTable[destPixelOffset]));

	if (gatherBottomRow)
	{
		const dword_t rowOffset = m_dwBufferWidth;
		const __m256i rowOffsetLanes = _mm256_set1_epi32(rowOffset);
		byteOffsets = _mm256_add_epi32(byteOffsets, rowOffsetLanes);
	}

	// Multiply by 2. RGB565 Pixels are 2 bytes wide.
	byteOffsets =
		_mm256_slli_epi32(
			byteOffsets,
			1);      // sizeof(word_t)

	//
	// Second stage:
	// Gather packed DWORDs from the read buffer.
	//
	return _mm256_i32gather_epi32(
		reinterpret_cast<const int*>(
			m_pReadBuffer16),
		byteOffsets,
		1);
}

/****************************************************************************
 * Exp7a Packed-Domain Math Kernel
 *
 * Performs:
 *   - Packed-Domain arithmetic
 *   - RGB565 reconstruction
 *   - Final SIMD lane packing
 *
 * Inputs:
 *   srcPixel12
 *   srcPixel34
 *
 * Returns:
 *   Eight RGB565 pixels packed into a 128-bit SIMD register,
 *   ready for storage.
 *
 *
 * IMPORTANT NOTE:
 *
 * There are two different and unrelated concepts of "packing"
 * in this algorithm. It is critical not to conflate them.
 *
 * Terminology:
 *
 *   "Packed-Domain"
 *       Two RGB565 pixels packed into a DWORD and processed
 *       using my original pseudo-SIMD algorithm.
 *
 *   "SIMD Lane Packing"
 *       AVX/SSE conversions between 32-bit and 16-bit SIMD lanes.
 *
 * Most of this function performs Packed-Domain arithmetic inside
 * unpacked SIMD lanes.
 *
 * The final stage performs SIMD lane packing:
 *
 *     DWORD lanes -> WORD lanes
 *
 * prior to returning the final RGB565 results.
 *
 ****************************************************************************/
static __forceinline __m128i Exp7a_AVX2_PackedDomainMathKernel128(__m256i srcPixel12, __m256i srcPixel34)
{
	const __m256i redMask = _mm256_set1_epi32(0xF800F800);
	const __m256i greenMask = _mm256_set1_epi32(0x07E007E0);
	const __m256i blueMask = _mm256_set1_epi32(0x001F001F);

	const __m256i decay63 = _mm256_set1_epi32(63);

	//
	// Packed-Domain Arithmetic
	//
	// Two RGB565 pixels are packed into each DWORD lane.
	//
	//     [Pixel1][Pixel2]
	//
	// The arithmetic below first operates on packed pixel pairs,
	// then combines the high and low packed halves before applying
	// decay.
	//
	// This is unrelated to the SIMD lane packing performed later
	// by _mm256_packus_epi32().
	//

	//
	// Red path.
	//
	__m256i red12 = _mm256_and_si256(srcPixel12, redMask); // get packed red bits for source pixels 1 and 2
	__m256i red12Div4 = _mm256_srli_epi32(red12, 2); // divide by 4, so the next sum operation doesn't overflow the 32bit lane
	__m256i redPackedAverage =
		_mm256_add_epi32(
			red12Div4,
			_mm256_srli_epi32(
				_mm256_and_si256(srcPixel34, redMask), // get packed red bits for source pixels 3 and 4
				2) // divide by 4, so the next sum operation doesn't overflow the 32bit lane
		); // sum the src12 and src34 red values, that have already been divided by 4, to produce the packed average

	// NOTE: The average will be in the low 16bits of redAverage. While the upper 16 bits has a value
	// (equivalent to redHi), we are not going to use those bits again after this next line of code.
	// This may cause confusion if you're debugging the code. The important thing to understand is that
	// this is an optimization to NOT remove the superfluous high 16bits now. The upper bits will be stripped
	// off as a part of the decay operation, therefore no need to waste cycles now to bitmask it away, only to bitmask *again* later.
	__m256i redHi = _mm256_srli_epi32(redPackedAverage, 16);
	__m256i redAverage = _mm256_add_epi32(redPackedAverage, redHi); // NOTE: The average is in the low 16bits. The upper upper 16 bits in redAverage are ignored beyond this point.

	const __m256i redDecayed =
		_mm256_and_si256(
			_mm256_srli_epi32(
				_mm256_mullo_epi32(redAverage, decay63),
				6),
			_mm256_set1_epi32(0x0000F800));


	//
	// Green path.
	//
	__m256i greenPackedSum =
		_mm256_add_epi32(
			_mm256_and_si256(srcPixel12, greenMask),
			_mm256_and_si256(srcPixel34, greenMask));
	__m256i greenHi = _mm256_srli_epi32(greenPackedSum, 16);
	__m256i greenSum = _mm256_add_epi32(greenPackedSum, greenHi); // NOTE: The sum is in the low 16bits. The upper upper 16 bits in greenSum are ignored beyond this point.
	const __m256i greenDecayed =
		_mm256_and_si256(
			_mm256_srli_epi32(
				_mm256_mullo_epi32(greenSum, decay63),
				8),
			_mm256_set1_epi32(0x000007E0));

	//
	// Blue path.
	//
	__m256i bluePackedSum =
		_mm256_add_epi32(
			_mm256_and_si256(srcPixel12, blueMask),
			_mm256_and_si256(srcPixel34, blueMask));
	__m256i blueHi = _mm256_srli_epi32(bluePackedSum, 16);
	__m256i blueSum = _mm256_add_epi32(bluePackedSum, blueHi); // NOTE: The sum is in the low 16bits. The upper upper 16 bits in blueSum are ignored beyond this point.
	const __m256i blueDecayed =
		_mm256_and_si256(
			_mm256_srli_epi32(
				_mm256_mullo_epi32(blueSum, decay63),
				8),
			_mm256_set1_epi32(0x0000001F));

	//
	// Recombine RGB565.
	//
	__m256i unpackedResult = _mm256_or_si256(
		_mm256_or_si256(
			redDecayed,
			greenDecayed),
		blueDecayed);


	//
	// SIMD lane packing
	// (DWORD lanes -> WORD lanes)
	//
	// Pack:
	//
	// 8 DWORD RGB565 values
	// ->
	// 8 WORD RGB565 values
	//
	__m256i packedResult = _mm256_packus_epi32(unpackedResult, _mm256_setzero_si256());
	packedResult = _mm256_permute4x64_epi64(packedResult, _MM_SHUFFLE(3, 1, 2, 0));
	__m128i finalPixels = _mm256_castsi256_si128(packedResult);

	return finalPixels;
}

/****************************************************************************
 * Exp7a
 *
 * AVX2 packed-DWORD SIMD implementation.
 *
 * Approach:
 *
 *     Preserves the Exp5 packed-DWORD arithmetic model while
 *     expanding SIMD width from 128-bit SSE registers to
 *     256-bit AVX2 registers.
 *
 *     Processes 8 packed DWORD lanes simultaneously instead of 4.
 *
 * Purpose:
 *
 *     - Establish a correct AVX2 baseline.
 *     - Measure the benefit of wider arithmetic.
 *     - Provide a foundation for future AVX gather/construction
 *       experiments.
 *
 ****************************************************************************/
void BitCanvas16::DoDelta_AVX2_experiment7a(
	const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 packed DWORD lanes
	// (twice Exp5's width).
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7a_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m256i packedDomainPixel12Lanes =
			Exp7a_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34Lanes =
			Exp7a_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp7a_AVX2_PackedDomainMathKernel128(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_store_si128(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

/****************************************************************************
 * Exp7b-A
 *
 * Investigate whether replacing the compiler-generated register
 * construction sequence with:
 *
 *     temporary array
 *     + _mm256_load_si256()
 *
 * improves Packed-Domain vector construction.
 *
 * Result:
 *     Catastrophically slower than Exp7a.
 *     Rejected after benchmarking.
 *
 ****************************************************************************/
void BitCanvas16::DoDelta_AVX2_experiment7bA(
	const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 packed DWORD lanes
	// (twice Exp5's width).
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m256i packedDomainPixel12Lanes =
			Exp7b_A_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34Lanes =
			Exp7b_A_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp7a_AVX2_PackedDomainMathKernel128(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_store_si128(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

/****************************************************************************
 * Exp7b-B1
 *
 * Investigate AVX2 gather support via _mm256_i32gather_epi32().
 *
 * Uses:
 *     Scalar transition-table loads
 *     + AVX2 gather from m_pReadBuffer16.
 *
 * Result:
 *     Catastrophically slower than Exp7a.
 *
 * Purpose:
 *     Establish whether hardware gathers are beneficial before
 *     pursuing additional gather optimizations.
 *
 ****************************************************************************/
void BitCanvas16::DoDelta_AVX2_experiment7bB1(
	const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 packed DWORD lanes
	// (twice Exp5's width).
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m256i packedDomainPixel12Lanes =
			Exp7b_B1_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34Lanes =
			Exp7b_B1_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp7a_AVX2_PackedDomainMathKernel128(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_store_si128(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

/****************************************************************************
 * Exp7b-B2
 *
 * Refines Exp7b-B1 by replacing scalar transition-table loads
 * with a direct 256-bit vector load:
 *
 *     _mm256_loadu_si256()
 *
 * before performing AVX2 gathers.
 *
 * Purpose:
 *     Eliminate construction of the gather-index vector through
 *     temporary stack memory and determine whether the transition-
 *     table load path is a major bottleneck.
 *
 * Result:
 *     Significant improvement over Exp7a and Exp7b-B1.
 *
 ****************************************************************************/
void BitCanvas16::DoDelta_AVX2_experiment7bB2(
	const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 packed DWORD lanes
	// (twice Exp5's width).
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m256i packedDomainPixel12Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp7a_AVX2_PackedDomainMathKernel128(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_store_si128(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}


__forceinline __m256i combine_sse_to_avx(__m128i resultA, __m128i resultB) {
	// 1. Promote the first 128-bit variable to a 256-bit register.
	// This places resultA in the lower 128 bits and zeros the upper 128 bits.
	__m256i combined = _mm256_castsi128_si256(resultA);

	// 2. Insert the second 128-bit variable into the upper half (index 1).
	// The '1' specifies the high 128-bit lane.
	combined = _mm256_inserti128_si256(combined, resultB, 1);

	return combined;
}

/****************************************************************************
 * Exp7b-B2
 *
 * Refines Exp7b-B2 by replacing widening write
 * to a direct 256-bit vector store:
 *
 *     _mm256_store_si256()
 *
 * after combining two results.
 *
 * Purpose:
 *     Reduce the number of writes attempting to increase throughput.
 *
 * Result:
 *     Maybe 4% improvement over Exp7b-B2.
 *
 ****************************************************************************/
void BitCanvas16::DoDelta_AVX2_experiment7c(
	const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 packed DWORD lanes
	// (twice Exp7b-B2's width).
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m256i packedDomainPixel12Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i resultA = Exp7a_AVX2_PackedDomainMathKernel128(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		__m256i packedDomainPixel12LanesB =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset + 8, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34LanesB =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset + 8, true /*gatherBottomRow*/);

		__m128i resultB = Exp7a_AVX2_PackedDomainMathKernel128(packedDomainPixel12LanesB, packedDomainPixel34LanesB);

		__m256i combined =
			combine_sse_to_avx(
				resultA,
				resultB);

		_mm256_store_si256(
			(__m256i*) & m_pWriteBuffer16[destPixelOffset],
			combined);

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail from Exp2.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}



/*********************************************************************
* @brief Adapt pseudo-SIMD to native SIMD, using simpler full native SIMD SSSE3 instructions.
*
* Adapt the pseudo-SIMD (scalar operations simulating SIMD within 32bit lanes) directly to full native SIMD for all operations.
*
* At the end of the arithmetic for each color, we need to ensure to remove any extraneous bits. This can be accomplished through a _bitmask_, or one extra _shift_ operation.
*
* This variant uses a standard Mask operation to clear bits after the arithmetic operations.
*
* @returns Output is 128 bits
**/
__forceinline __m128i Exp7d_AVX2_AdaptedPackedDomainMathKernel128_Mask(__m256i srcPixel12, __m256i srcPixel34)
{
	const __m256i greenMask = _mm256_set1_epi16(GREENMASK16);
	const __m256i blueMask = _mm256_set1_epi16(BLUEMASK16);

	const __m256i _redMask = _mm256_set1_epi16(_REDMASK16);
	const __m256i _greenMask = _mm256_set1_epi16(_GREENMASK16);

	const __m256i decay63 = _mm256_set1_epi16(63);



	// RED
	// Shift by REDSHIFT16
	///////////// Mask by REDMASK16 (not necessary)
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by REDSHIFT16 (or:)
	// Shift L by REDSHIFT16-8
	// Mask by _REDMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// GREEN
	// Shift by GREENSHIFT16
	// Mask by GREENMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by GREENSHIFT16 (or:)
	// Shift R by 8-GREENSHIFT16
	// Mask by _GREENMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// BLUE
	////////// Shift by BLUESHIFT16 (not necessary)
	// Mask by BLUEMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	// Shift R by 6+2 (divide by 4 and 64)
	/////////// Mask by _BLUEMASK16 (not necessary)

	//
	// RED
	//
	__m256i red12 = _mm256_srli_epi16(srcPixel12, REDSHIFT16);
	__m256i red34 = _mm256_srli_epi16(srcPixel34, REDSHIFT16);
	__m256i red13_24 = _mm256_add_epi16(red12, red34);
	__m256i red1234 = _mm256_hadd_epi16(red13_24, red13_24);
	__m256i red = _mm256_mullo_epi16(red1234, decay63);
	red = _mm256_slli_epi16(red, REDSHIFT16 - 8);
	red = _mm256_and_si256(red, _redMask);
	//red = _mm256_srli_epi16(red, 8);
	//red = _mm256_slli_epi16(red, REDSHIFT16);

	//
	// GREEN
	//
	__m256i green12 = _mm256_srli_epi16(srcPixel12, GREENSHIFT16);
	green12 = _mm256_and_si256(green12, greenMask);
	__m256i green34 = _mm256_srli_epi16(srcPixel34, GREENSHIFT16);
	green34 = _mm256_and_si256(green34, greenMask);
	__m256i green13_24 = _mm256_add_epi16(green12, green34);
	__m256i green1234 = _mm256_hadd_epi16(green13_24, green13_24);
	__m256i green = _mm256_mullo_epi16(green1234, decay63);
	green = _mm256_srli_epi16(green, 8 - GREENSHIFT16);
	green = _mm256_and_si256(green, _greenMask);
	//green = _mm256_srli_epi16(green, 8);
	//green = _mm256_slli_epi16(green, GREENSHIFT16);

	//
	// BLUE
	//
	__m256i blue12 = _mm256_and_si256(srcPixel12, blueMask);
	__m256i blue34 = _mm256_and_si256(srcPixel34, blueMask);
	__m256i blue13_24 = _mm256_add_epi16(blue12, blue34);
	__m256i blue1234 = _mm256_hadd_epi16(blue13_24, blue13_24);
	__m256i blue = _mm256_mullo_epi16(blue1234, decay63);
	blue = _mm256_srli_epi16(blue, 8);

	//
	// Pack final RGB565 values.
	//
	__m256i result =
		_mm256_or_si256(
			_mm256_or_si256(red, green),
			blue);

	// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
	//
	// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
	__m256i resultPermuted = _mm256_permute4x64_epi64(result, _MM_SHUFFLE(3, 1, 2, 0));
	__m128i finalPixels = _mm256_castsi256_si128(resultPermuted);
	return finalPixels;
}


/*********************************************************************
* @brief Adapt pseudo-SIMD to native SIMD, using simpler full native SIMD SSSE3 instructions.
*
* Adapt the pseudo-SIMD (scalar operations simulating SIMD within 32bit lanes) directly to full native SIMD for all operations.
*
* At the end of the arithmetic for each color, we need to ensure to remove any extraneous bits. This can be accomplished through a _bitmask_, or one extra _shift_ operation.
*
* This variant Shifts 1 extra time instead of masking to clear bits after the arithmetic operations.
*
* This appears to do less work than the Mask variant, but performance is so similar, it's unclear if either variant has an advantage.
*
* @returns Output is 128 bits
**/
__forceinline __m128i Exp7d_AVX2_AdaptedPackedDomainMathKernel128_Shift(__m256i srcPixel12, __m256i srcPixel34)
{
	const __m256i greenMask = _mm256_set1_epi16(GREENMASK16);
	const __m256i blueMask = _mm256_set1_epi16(BLUEMASK16);
	const __m256i decay63 = _mm256_set1_epi16(63);



	// RED
	// Shift by REDSHIFT16
	///////////// Mask by REDMASK16 (not necessary)
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by REDSHIFT16 (or:)
	// Shift L by REDSHIFT16-8
	// Mask by _REDMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// GREEN
	// Shift by GREENSHIFT16
	// Mask by GREENMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by GREENSHIFT16 (or:)
	// Shift L by GREENSHIFT16-8
	// Mask by _GREENMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// BLUE
	////////// Shift by BLUESHIFT16 (not necessary)
	// Mask by BLUEMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	// Shift R by 6+2 (divide by 4 and 64)
	/////////// Mask by _BLUEMASK16 (not necessary)

	//
	// RED
	//
	__m256i red12 = _mm256_srli_epi16(srcPixel12, REDSHIFT16);
	__m256i red34 = _mm256_srli_epi16(srcPixel34, REDSHIFT16);
	__m256i red13_24 = _mm256_add_epi16(red12, red34);
	__m256i red1234 = _mm256_hadd_epi16(red13_24, red13_24);
	__m256i red = _mm256_mullo_epi16(red1234, decay63);
	//red = _mm256_slli_epi16(red, REDSHIFT16 - 8);
	//red = _mm256_and_si256(red, _redMask);
	red = _mm256_srli_epi16(red, 8);
	red = _mm256_slli_epi16(red, REDSHIFT16);

	//
	// GREEN
	//
	__m256i green12 = _mm256_srli_epi16(srcPixel12, GREENSHIFT16);
	green12 = _mm256_and_si256(green12, greenMask);
	__m256i green34 = _mm256_srli_epi16(srcPixel34, GREENSHIFT16);
	green34 = _mm256_and_si256(green34, greenMask);
	__m256i green13_24 = _mm256_add_epi16(green12, green34);
	__m256i green1234 = _mm256_hadd_epi16(green13_24, green13_24);
	__m256i green = _mm256_mullo_epi16(green1234, decay63);
	//green = _mm256_srli_epi16(green, 8 - GREENSHIFT16);
	//green = _mm256_and_si256(green, _greenMask);
	green = _mm256_srli_epi16(green, 8);
	green = _mm256_slli_epi16(green, GREENSHIFT16);

	//
	// BLUE
	//
	__m256i blue12 = _mm256_and_si256(srcPixel12, blueMask);
	__m256i blue34 = _mm256_and_si256(srcPixel34, blueMask);
	__m256i blue13_24 = _mm256_add_epi16(blue12, blue34);
	__m256i blue1234 = _mm256_hadd_epi16(blue13_24, blue13_24);
	__m256i blue = _mm256_mullo_epi16(blue1234, decay63);
	blue = _mm256_srli_epi16(blue, 8);

	//
	// Pack final RGB565 values.
	//
	__m256i result =
		_mm256_or_si256(
			_mm256_or_si256(red, green),
			blue);

	// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
	//
	// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
	__m256i resultPermuted = _mm256_permute4x64_epi64(result, _MM_SHUFFLE(3, 1, 2, 0));
	__m128i finalPixels = _mm256_castsi256_si128(resultPermuted);
	return finalPixels;
}



void BitCanvas16::DoDelta_AVX2_experiment7d_Mask(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 packed DWORD lanes
	// (twice Exp5's width).
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m256i packedDomainPixel12Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp7d_AVX2_AdaptedPackedDomainMathKernel128_Mask(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_store_si128(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas16::DoDelta_AVX2_experiment7d_Shift(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 8 packed DWORD lanes
	// (twice Exp5's width).
	//
	while (destPixelOffset + 7 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m256i packedDomainPixel12Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m256i packedDomainPixel34Lanes =
			Exp7b_B2_BuildPackedDomainVector256(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m128i finalPixels = Exp7d_AVX2_AdaptedPackedDomainMathKernel128_Shift(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm_store_si128(
			(__m128i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 8;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}


// Traditional algorithm, probably faster than Exp7d_MathKernel (but Exp2 Gather is slower than Exp7d_Gather)
// Output is 256bits
__forceinline __m256i Exp8a_AVX2_TraditionalMathKernel256(const __m256i a, const __m256i b, const __m256i c, const __m256i d)
{
	const __m256i redMask =
		_mm256_set1_epi16(_REDMASK16);

	const __m256i greenMask =
		_mm256_set1_epi16(_GREENMASK16);

	const __m256i blueMask =
		_mm256_set1_epi16(_BLUEMASK16);

	const __m256i decay63 =
		_mm256_set1_epi16(63);

	__m256i r =
		_mm256_add_epi16(
			_mm256_add_epi16(
				_mm256_srli_epi16(
					_mm256_and_si256(a, redMask),
					REDSHIFT16),
				_mm256_srli_epi16(
					_mm256_and_si256(b, redMask),
					REDSHIFT16)),
			_mm256_add_epi16(
				_mm256_srli_epi16(
					_mm256_and_si256(c, redMask),
					REDSHIFT16),
				_mm256_srli_epi16(
					_mm256_and_si256(d, redMask),
					REDSHIFT16)));

	__m256i g =
		_mm256_add_epi16(
			_mm256_add_epi16(
				_mm256_srli_epi16(
					_mm256_and_si256(a, greenMask),
					GREENSHIFT16),
				_mm256_srli_epi16(
					_mm256_and_si256(b, greenMask),
					GREENSHIFT16)),
			_mm256_add_epi16(
				_mm256_srli_epi16(
					_mm256_and_si256(c, greenMask),
					GREENSHIFT16),
				_mm256_srli_epi16(
					_mm256_and_si256(d, greenMask),
					GREENSHIFT16)));

	__m256i bl =
		_mm256_add_epi16(
			_mm256_add_epi16(
				_mm256_and_si256(a, blueMask),
				_mm256_and_si256(b, blueMask)),
			_mm256_add_epi16(
				_mm256_and_si256(c, blueMask),
				_mm256_and_si256(d, blueMask)));

	r = _mm256_srli_epi16(
		_mm256_mullo_epi16(r, decay63),
		8);

	g = _mm256_srli_epi16(
		_mm256_mullo_epi16(g, decay63),
		8);

	bl = _mm256_srli_epi16(
		_mm256_mullo_epi16(bl, decay63),
		8);

	r = _mm256_slli_epi16(r, REDSHIFT16);
	g = _mm256_slli_epi16(g, GREENSHIFT16);

	const __m256i result =
		_mm256_or_si256(
			_mm256_or_si256(r, g),
			bl);

	return result;
}

// Traditional algorithm, probably faster than Exp7d_MathKernel (but Exp2 Gather is slower than Exp7d_Gather)
// try to relieve register pressure in Exp8a_AVX2_TraditionalMathKernel256
// Micro-optimization: Remove unnecessary redMask
// Output is 256bits
__forceinline __m256i Exp8c_AVX2_TraditionalMathKernel256(const __m256i a, const __m256i b, const __m256i c, const __m256i d)
{
	const __m256i greenMask =
		_mm256_set1_epi16(_GREENMASK16);

	const __m256i blueMask =
		_mm256_set1_epi16(_BLUEMASK16);

	const __m256i decay63 =
		_mm256_set1_epi16(63);

	__m256i r =
		_mm256_add_epi16(
			_mm256_add_epi16(
				_mm256_srli_epi16(
					a,
					REDSHIFT16),
				_mm256_srli_epi16(
					b,
					REDSHIFT16)),
			_mm256_add_epi16(
				_mm256_srli_epi16(
					c,
					REDSHIFT16),
				_mm256_srli_epi16(
					d,
					REDSHIFT16)));

	r = _mm256_srli_epi16(
		_mm256_mullo_epi16(r, decay63),
		8);
	r = _mm256_slli_epi16(r, REDSHIFT16);

	__m256i g =
		_mm256_add_epi16(
			_mm256_add_epi16(
				_mm256_srli_epi16(
					_mm256_and_si256(a, greenMask),
					GREENSHIFT16),
				_mm256_srli_epi16(
					_mm256_and_si256(b, greenMask),
					GREENSHIFT16)),
			_mm256_add_epi16(
				_mm256_srli_epi16(
					_mm256_and_si256(c, greenMask),
					GREENSHIFT16),
				_mm256_srli_epi16(
					_mm256_and_si256(d, greenMask),
					GREENSHIFT16)));

	g = _mm256_srli_epi16(
		_mm256_mullo_epi16(g, decay63),
		8);
	g = _mm256_slli_epi16(g, GREENSHIFT16);

	__m256i bl =
		_mm256_add_epi16(
			_mm256_add_epi16(
				_mm256_and_si256(a, blueMask),
				_mm256_and_si256(b, blueMask)),
			_mm256_add_epi16(
				_mm256_and_si256(c, blueMask),
				_mm256_and_si256(d, blueMask)));

	bl = _mm256_srli_epi16(
		_mm256_mullo_epi16(bl, decay63),
		8);

	const __m256i result =
		_mm256_or_si256(
			_mm256_or_si256(r, g),
			bl);

	return result;
}


void BitCanvas16::DoDelta_AVX2_experiment8a(const PIXELMAP* lpTransitionTable)
{
	const dword_t bufferLength =
		m_dwBufferWidth * m_dwBufferHeight;

	dword_t destPixelOffset = 0;

	while (destPixelOffset + 15 < bufferLength)
	{
		dword_t p[16];
		dword_t p3[16];

		for (int i = 0; i < _countof(p); ++i)
		{
			p[i] =
				lpTransitionTable[destPixelOffset + i];

			p3[i] =
				p[i] + m_dwBufferWidth;
		}

		const __m256i a =
			_mm256_set_epi16(
				m_pReadBuffer16[p[15]],
				m_pReadBuffer16[p[14]],
				m_pReadBuffer16[p[13]],
				m_pReadBuffer16[p[12]],
				m_pReadBuffer16[p[11]],
				m_pReadBuffer16[p[10]],
				m_pReadBuffer16[p[9]],
				m_pReadBuffer16[p[8]],
				m_pReadBuffer16[p[7]],
				m_pReadBuffer16[p[6]],
				m_pReadBuffer16[p[5]],
				m_pReadBuffer16[p[4]],
				m_pReadBuffer16[p[3]],
				m_pReadBuffer16[p[2]],
				m_pReadBuffer16[p[1]],
				m_pReadBuffer16[p[0]]);

		const __m256i b =
			_mm256_set_epi16(
				m_pReadBuffer16[p[15] + 1],
				m_pReadBuffer16[p[14] + 1],
				m_pReadBuffer16[p[13] + 1],
				m_pReadBuffer16[p[12] + 1],
				m_pReadBuffer16[p[11] + 1],
				m_pReadBuffer16[p[10] + 1],
				m_pReadBuffer16[p[9] + 1],
				m_pReadBuffer16[p[8] + 1],
				m_pReadBuffer16[p[7] + 1],
				m_pReadBuffer16[p[6] + 1],
				m_pReadBuffer16[p[5] + 1],
				m_pReadBuffer16[p[4] + 1],
				m_pReadBuffer16[p[3] + 1],
				m_pReadBuffer16[p[2] + 1],
				m_pReadBuffer16[p[1] + 1],
				m_pReadBuffer16[p[0] + 1]);

		const __m256i c =
			_mm256_set_epi16(
				m_pReadBuffer16[p3[15]],
				m_pReadBuffer16[p3[14]],
				m_pReadBuffer16[p3[13]],
				m_pReadBuffer16[p3[12]],
				m_pReadBuffer16[p3[11]],
				m_pReadBuffer16[p3[10]],
				m_pReadBuffer16[p3[9]],
				m_pReadBuffer16[p3[8]],
				m_pReadBuffer16[p3[7]],
				m_pReadBuffer16[p3[6]],
				m_pReadBuffer16[p3[5]],
				m_pReadBuffer16[p3[4]],
				m_pReadBuffer16[p3[3]],
				m_pReadBuffer16[p3[2]],
				m_pReadBuffer16[p3[1]],
				m_pReadBuffer16[p3[0]]);

		const __m256i d =
			_mm256_set_epi16(
				m_pReadBuffer16[p3[15] + 1],
				m_pReadBuffer16[p3[14] + 1],
				m_pReadBuffer16[p3[13] + 1],
				m_pReadBuffer16[p3[12] + 1],
				m_pReadBuffer16[p3[11] + 1],
				m_pReadBuffer16[p3[10] + 1],
				m_pReadBuffer16[p3[9] + 1],
				m_pReadBuffer16[p3[8] + 1],
				m_pReadBuffer16[p3[7] + 1],
				m_pReadBuffer16[p3[6] + 1],
				m_pReadBuffer16[p3[5] + 1],
				m_pReadBuffer16[p3[4] + 1],
				m_pReadBuffer16[p3[3] + 1],
				m_pReadBuffer16[p3[2] + 1],
				m_pReadBuffer16[p3[1] + 1],
				m_pReadBuffer16[p3[0] + 1]);

		const __m256i result = Exp8a_AVX2_TraditionalMathKernel256(a, b, c, d);

		_mm256_store_si256(
			reinterpret_cast<__m256i*>(
				&m_pWriteBuffer16[destPixelOffset]),
			result);

		destPixelOffset += 16;
	}

	//
	// Scalar tail.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}


__forceinline __m256i
BitCanvas16::Exp8b_BuildTraditionalVector256(
	const PIXELMAP* lpTransitionTable,
	const dword_t destPixelOffset,
	dword_t rowOffset)
{
	__m256i offsets =
		_mm256_load_si256(
			reinterpret_cast<const __m256i*>(
				&lpTransitionTable[destPixelOffset]));

	if (rowOffset)
	{
		offsets =
			_mm256_add_epi32(
				offsets,
				_mm256_set1_epi32(rowOffset));
	}

	// RGB565 pixels are 16-bit.
	// Gather DWORDs containing:
	//
	//     pixel[n]
	//     pixel[n + 1]
	//
	offsets =
		_mm256_slli_epi32(
			offsets,
			1);

	return _mm256_i32gather_epi32(
		reinterpret_cast<const int*>(
			m_pReadBuffer16),
		offsets,
		1);
}

void BitCanvas16::DoDelta_AVX2_experiment8b(const PIXELMAP* lpTransitionTable)
{
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	const __m256i lowMask = _mm256_set1_epi32(0x0000FFFF);
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 15 < bufferLength)
	{
		const __m256i topA = Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset, 0);
		const __m256i topB = Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset + 8, 0);
		const __m256i bottomA = Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i bottomB = Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset + 8, m_dwBufferWidth);

		//------------------------------------------------------------------
		// Extract p1/p2 from gathered DWORDs.
		//------------------------------------------------------------------

		const __m256i aLo = _mm256_and_si256(topA, lowMask);
		const __m256i aHi = _mm256_and_si256(topB, lowMask);
		const __m256i bLo = _mm256_srli_epi32(topA, 16);
		const __m256i bHi = _mm256_srli_epi32(topB, 16);
		const __m256i cLo = _mm256_and_si256(bottomA, lowMask);
		const __m256i cHi = _mm256_and_si256(bottomB, lowMask);
		const __m256i dLo = _mm256_srli_epi32(bottomA, 16);
		const __m256i dHi = _mm256_srli_epi32(bottomB, 16);

		//------------------------------------------------------------------
		// Convert 16 DWORD lanes -> 16 WORD lanes.
		//------------------------------------------------------------------

		const __m256i a = _mm256_permute4x64_epi64(_mm256_packus_epi32(aLo, aHi), _MM_SHUFFLE(3, 1, 2, 0));
		const __m256i b = _mm256_permute4x64_epi64(_mm256_packus_epi32(bLo, bHi), _MM_SHUFFLE(3, 1, 2, 0));
		const __m256i c = _mm256_permute4x64_epi64(_mm256_packus_epi32(cLo, cHi), _MM_SHUFFLE(3, 1, 2, 0));
		const __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi32(dLo, dHi), _MM_SHUFFLE(3, 1, 2, 0));

		const __m256i result = Exp8a_AVX2_TraditionalMathKernel256(a, b, c, d);

		_mm256_store_si256(
			reinterpret_cast<__m256i*>(
				&m_pWriteBuffer16[destPixelOffset]),
			result);

		destPixelOffset += 16;
	}

	//
	// Scalar tail.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Remove unnecessary redMask
void BitCanvas16::DoDelta_AVX2_experiment8c(const PIXELMAP* lpTransitionTable)
{
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	const __m256i lowMask = _mm256_set1_epi32(0x0000FFFF);
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 15 < bufferLength)
	{
		const __m256i topA = Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset, 0);
		const __m256i topB =Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset + 8, 0);
		const __m256i bottomA = Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m256i bottomB = Exp8b_BuildTraditionalVector256(lpTransitionTable, destPixelOffset + 8, m_dwBufferWidth);

		//------------------------------------------------------------------
		// Extract p1/p2 from gathered DWORDs.
		//------------------------------------------------------------------

		const __m256i aLo = _mm256_and_si256(topA, lowMask);
		const __m256i aHi = _mm256_and_si256(topB, lowMask);
		const __m256i bLo = _mm256_srli_epi32(topA, 16);
		const __m256i bHi = _mm256_srli_epi32(topB, 16);
		const __m256i cLo = _mm256_and_si256(bottomA, lowMask);
		const __m256i cHi = _mm256_and_si256(bottomB, lowMask);
		const __m256i dLo = _mm256_srli_epi32(bottomA, 16);
		const __m256i dHi = _mm256_srli_epi32(bottomB, 16);

		//------------------------------------------------------------------
		// Convert 16 DWORD lanes -> 16 WORD lanes.
		//------------------------------------------------------------------

		const __m256i a = _mm256_permute4x64_epi64(_mm256_packus_epi32(aLo, aHi), _MM_SHUFFLE(3, 1, 2, 0));
		const __m256i b = _mm256_permute4x64_epi64(_mm256_packus_epi32(bLo, bHi), _MM_SHUFFLE(3, 1, 2, 0));
		const __m256i c = _mm256_permute4x64_epi64(_mm256_packus_epi32(cLo, cHi), _MM_SHUFFLE(3, 1, 2, 0));
		const __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi32(dLo, dHi), _MM_SHUFFLE(3, 1, 2, 0));

		const __m256i result = Exp8c_AVX2_TraditionalMathKernel256(a, b, c, d);

		_mm256_store_si256(
			reinterpret_cast<__m256i*>(
				&m_pWriteBuffer16[destPixelOffset]),
			result);

		destPixelOffset += 16;
	}

	//
	// Scalar tail.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}



// Traditional algorithm, probably faster than Exp7d_MathKernel (but Exp2 Gather is slower than Exp7d_Gather)
// try to relieve register pressure in Exp8a_AVX2_TraditionalMathKernel256
// Micro-optimization: Remove unnecessary redMask
// Output is 256bits
__forceinline __m512i Exp10a_AVX512_TraditionalMathKernel512(const __m512i a, const __m512i b, const __m512i c, const __m512i d)
{
	const __m512i greenMask = _mm512_set1_epi16(_GREENMASK16);
	const __m512i blueMask = _mm512_set1_epi16(_BLUEMASK16);
	const __m512i decay63 = _mm512_set1_epi16(63);

	__m512i r =
		_mm512_add_epi16(
			_mm512_add_epi16(
				_mm512_srli_epi16(
					a,
					REDSHIFT16),
				_mm512_srli_epi16(
					b,
					REDSHIFT16)),
			_mm512_add_epi16(
				_mm512_srli_epi16(
					c,
					REDSHIFT16),
				_mm512_srli_epi16(
					d,
					REDSHIFT16)));

	r = _mm512_srli_epi16(
		_mm512_mullo_epi16(r, decay63),
		8);
	r = _mm512_slli_epi16(r, REDSHIFT16);

	__m512i g =
		_mm512_add_epi16(
			_mm512_add_epi16(
				_mm512_srli_epi16(
					_mm512_and_si512(a, greenMask),
					GREENSHIFT16),
				_mm512_srli_epi16(
					_mm512_and_si512(b, greenMask),
					GREENSHIFT16)),
			_mm512_add_epi16(
				_mm512_srli_epi16(
					_mm512_and_si512(c, greenMask),
					GREENSHIFT16),
				_mm512_srli_epi16(
					_mm512_and_si512(d, greenMask),
					GREENSHIFT16)));

	g = _mm512_srli_epi16(
		_mm512_mullo_epi16(g, decay63),
		8);
	g = _mm512_slli_epi16(g, GREENSHIFT16);

	__m512i bl =
		_mm512_add_epi16(
			_mm512_add_epi16(
				_mm512_and_si512(a, blueMask),
				_mm512_and_si512(b, blueMask)),
			_mm512_add_epi16(
				_mm512_and_si512(c, blueMask),
				_mm512_and_si512(d, blueMask)));

	bl = _mm512_srli_epi16(
		_mm512_mullo_epi16(bl, decay63),
		8);

	const __m512i result =
		_mm512_or_si512(
			_mm512_or_si512(r, g),
			bl);

	return result;
}
// AVX512 proof of concept, Traditional Arithmetic investigation (port Exp8c)
void BitCanvas16::DoDelta_AVX512_experiment10a(const PIXELMAP* lpTransitionTable)
{
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	const __m512i lowMask = _mm512_set1_epi32(0x0000FFFF);
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 31 < bufferLength)
	{
		const __m512i topA = Exp10a_BuildTraditionalVector512(lpTransitionTable, destPixelOffset, 0);
		const __m512i topB = Exp10a_BuildTraditionalVector512(lpTransitionTable, destPixelOffset + 16, 0);
		const __m512i bottomA = Exp10a_BuildTraditionalVector512(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m512i bottomB = Exp10a_BuildTraditionalVector512(lpTransitionTable, destPixelOffset + 16, m_dwBufferWidth);

		//------------------------------------------------------------------
		// Extract p1/p2 from gathered DWORDs.
		//------------------------------------------------------------------

		const __m512i aLo = _mm512_and_si512(topA, lowMask);
		const __m512i aHi = _mm512_and_si512(topB, lowMask);
		const __m512i bLo = _mm512_srli_epi32(topA, 16);
		const __m512i bHi = _mm512_srli_epi32(topB, 16);
		const __m512i cLo = _mm512_and_si512(bottomA, lowMask);
		const __m512i cHi = _mm512_and_si512(bottomB, lowMask);
		const __m512i dLo = _mm512_srli_epi32(bottomA, 16);
		const __m512i dHi = _mm512_srli_epi32(bottomB, 16);

		//------------------------------------------------------------------
		// Convert 16 DWORD lanes -> 16 WORD lanes.
		//------------------------------------------------------------------

		// NOTE: _mm512_permutexvar_epi64 is different from _mm512_permute4x64_epi64
		const __m512i indices = _mm512_set_epi64(7, 5, 3, 1, 6, 4, 2, 0); // _MM_SHUFFLE(3, 1, 2, 0);
		const __m512i a = _mm512_permutexvar_epi64(indices, _mm512_packus_epi32(aLo, aHi));
		const __m512i b = _mm512_permutexvar_epi64(indices, _mm512_packus_epi32(bLo, bHi));
		const __m512i c = _mm512_permutexvar_epi64(indices, _mm512_packus_epi32(cLo, cHi));
		const __m512i d = _mm512_permutexvar_epi64(indices, _mm512_packus_epi32(dLo, dHi));

		const __m512i result = Exp10a_AVX512_TraditionalMathKernel512(a, b, c, d);

		_mm512_store_si512(
			reinterpret_cast<__m512i*>(
				&m_pWriteBuffer16[destPixelOffset]),
			result);

		destPixelOffset += 32;
	}

	//
	// Scalar tail.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

__forceinline __m512i BitCanvas16::Exp10a_BuildTraditionalVector512(const PIXELMAP* lpTransitionTable, const dword_t destPixelOffset, dword_t rowOffset)
{
	__m512i offsets =
		_mm512_load_si512(
			reinterpret_cast<const __m512i*>(
				&lpTransitionTable[destPixelOffset]));

	if (rowOffset)
	{
		offsets =
			_mm512_add_epi32(
				offsets,
				_mm512_set1_epi32(rowOffset));
	}

	// RGB565 pixels are 16-bit.
	// Gather DWORDs containing:
	//
	//     pixel[n]
	//     pixel[n + 1]
	//
	offsets =
		_mm512_slli_epi32(
			offsets,
			1);

	//_mm256_i32gather_epi32()
	return _mm512_i32gather_epi32(
		offsets,
		reinterpret_cast<const int*>(
			m_pReadBuffer16),
		1);
}

// There is no _mm512_hadd_epi16
// Luckily, the replacement is so compact that the lack of a native horizontal-add instruction is almost irrelevant for this workload.
__forceinline __m512i simulate_avx512_hadd_epi16(__m512i a)
{
	// 1. Shift the register by 2 bytes (one 16-bit word)
	// This aligns the 'high' word of each pair with the 'low' word
	__m512i shifted = _mm512_alignr_epi8(a, a, 2);

	// 2. Perform a standard vertical addition
	// This produces: [low0+high0, high0+low1, low1+high1, high1+low2, ...]
	// This adds: (element 0 + element 1), (element 1 + element 2), etc.
	__m512i summed = _mm512_add_epi16(a, shifted);

	return summed;

	// This part was unnecessary for our application,
	// it may be necessary for other applications:

#if 0
	// 3. Mask out the "overlapping" sums
	// We only want the sums at indices 0, 2, 4, 6...
	// This mask has 1s at even positions and 0s at odd positions
	__m512i mask = _mm512_set_epi16(
		0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1,
		0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1
	);

	// Use the mask to keep only the desired sums
	return _mm512_and_si512(summed, mask);
#endif
}

/*********************************************************************
* @brief Adapt pseudo-SIMD to native SIMD, using simpler full native SIMD SSSE3 instructions.
*
* Adapt the pseudo-SIMD (scalar operations simulating SIMD within 32bit lanes) directly to full native SIMD for all operations.
*
* At the end of the arithmetic for each color, we need to ensure to remove any extraneous bits. This can be accomplished through a _bitmask_, or one extra _shift_ operation.
*
* This variant uses a standard Mask operation to clear bits after the arithmetic operations.
*
* @returns Output is 256 bits
**/
__forceinline __m256i Exp11a_AVX512_AdaptedPackedDomainMathKernel256_Mask(__m512i srcPixel12, __m512i srcPixel34)
{
	const __m512i greenMask = _mm512_set1_epi16(GREENMASK16);
	const __m512i blueMask = _mm512_set1_epi16(BLUEMASK16);

	const __m512i _redMask = _mm512_set1_epi16(_REDMASK16);
	const __m512i _greenMask = _mm512_set1_epi16(_GREENMASK16);

	const __m512i decay63 = _mm512_set1_epi16(63);



	// RED
	// Shift by REDSHIFT16
	///////////// Mask by REDMASK16 (not necessary)
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by REDSHIFT16 (or:)
	// Shift L by REDSHIFT16-8
	// Mask by _REDMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// GREEN
	// Shift by GREENSHIFT16
	// Mask by GREENMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by GREENSHIFT16 (or:)
	// Shift R by 8-GREENSHIFT16
	// Mask by _GREENMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// BLUE
	////////// Shift by BLUESHIFT16 (not necessary)
	// Mask by BLUEMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	// Shift R by 6+2 (divide by 4 and 64)
	/////////// Mask by _BLUEMASK16 (not necessary)

	//
	// RED
	//
	__m512i red12 = _mm512_srli_epi16(srcPixel12, REDSHIFT16);
	__m512i red34 = _mm512_srli_epi16(srcPixel34, REDSHIFT16);
	__m512i red13_24 = _mm512_add_epi16(red12, red34);
	__m512i red1234 = simulate_avx512_hadd_epi16(red13_24);
	__m512i red = _mm512_mullo_epi16(red1234, decay63);
	red = _mm512_slli_epi16(red, REDSHIFT16 - 8);
	red = _mm512_and_si512(red, _redMask);
	//red = _mm512_srli_epi16(red, 8);
	//red = _mm512_slli_epi16(red, REDSHIFT16);

	//
	// GREEN
	//
	__m512i green12 = _mm512_srli_epi16(srcPixel12, GREENSHIFT16);
	green12 = _mm512_and_si512(green12, greenMask);
	__m512i green34 = _mm512_srli_epi16(srcPixel34, GREENSHIFT16);
	green34 = _mm512_and_si512(green34, greenMask);
	__m512i green13_24 = _mm512_add_epi16(green12, green34);
	__m512i green1234 = simulate_avx512_hadd_epi16(green13_24);
	__m512i green = _mm512_mullo_epi16(green1234, decay63);
	green = _mm512_srli_epi16(green, 8 - GREENSHIFT16);
	green = _mm512_and_si512(green, _greenMask);
	//green = _mm512_srli_epi16(green, 8);
	//green = _mm512_slli_epi16(green, GREENSHIFT16);

	//
	// BLUE
	//
	__m512i blue12 = _mm512_and_si512(srcPixel12, blueMask);
	__m512i blue34 = _mm512_and_si512(srcPixel34, blueMask);
	__m512i blue13_24 = _mm512_add_epi16(blue12, blue34);
	__m512i blue1234 = simulate_avx512_hadd_epi16(blue13_24);
	__m512i blue = _mm512_mullo_epi16(blue1234, decay63);
	blue = _mm512_srli_epi16(blue, 8);

	//
	// Pack final RGB565 values.
	//
	__m512i result =
		_mm512_or_si512(
			_mm512_or_si512(red, green),
			blue);

	__m512i indices = _mm512_set_epi16(
		31, 29, 27, 25, 23, 21, 19, 17, 15, 13, 11, 9, 7, 5, 3, 1, // Odds
		30, 28, 26, 24, 22, 20, 18, 16, 14, 12, 10, 8, 6, 4, 2, 0  // Evens
	);
	__m512i resultPermuted = _mm512_permutexvar_epi16(indices, result);
	__m256i finalPixels = _mm512_castsi512_si256(resultPermuted);
	return finalPixels;
}


/*********************************************************************
* @brief Adapt pseudo-SIMD to native SIMD, using simpler full native SIMD SSSE3 instructions.
*
* Adapt the pseudo-SIMD (scalar operations simulating SIMD within 32bit lanes) directly to full native SIMD for all operations.
*
* At the end of the arithmetic for each color, we need to ensure to remove any extraneous bits. This can be accomplished through a _bitmask_, or one extra _shift_ operation.
*
* This variant Shifts 1 extra time instead of masking to clear bits after the arithmetic operations.
*
* This appears to do less work than the Mask variant, but performance is so similar, it's unclear if either variant has an advantage.
*
* @returns Output is 256 bits
**/
__forceinline __m256i Exp11a_AVX512_AdaptedPackedDomainMathKernel256_Shift(__m512i srcPixel12, __m512i srcPixel34)
{
	const __m512i greenMask = _mm512_set1_epi16(GREENMASK16);
	const __m512i blueMask = _mm512_set1_epi16(BLUEMASK16);
	const __m512i decay63 = _mm512_set1_epi16(63);



	// RED
	// Shift by REDSHIFT16
	///////////// Mask by REDMASK16 (not necessary)
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by REDSHIFT16 (or:)
	// Shift L by REDSHIFT16-8
	// Mask by _REDMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// GREEN
	// Shift by GREENSHIFT16
	// Mask by GREENMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	//// Shift R by 6+2 (divide by 4 and 64)
	//// Shift L by GREENSHIFT16 (or:)
	// Shift L by GREENSHIFT16-8
	// Mask by _GREENMASK16 (or use the ShiftR to truncate the bits. I have a feeling Shifts are faster than masks, or will involve fewer registers)

	// BLUE
	////////// Shift by BLUESHIFT16 (not necessary)
	// Mask by BLUEMASK16
	// Sum the srcPixel12 and srcPixel34
	// SSSE3 horizontal sum the adjacent pixels.
	// Multiply by 63 (Apply decay)
	// Shift R by 6+2 (divide by 4 and 64)
	/////////// Mask by _BLUEMASK16 (not necessary)

	//
	// RED
	//
	__m512i red12 = _mm512_srli_epi16(srcPixel12, REDSHIFT16);
	__m512i red34 = _mm512_srli_epi16(srcPixel34, REDSHIFT16);
	__m512i red13_24 = _mm512_add_epi16(red12, red34);
	__m512i red1234 = simulate_avx512_hadd_epi16(red13_24);
	__m512i red = _mm512_mullo_epi16(red1234, decay63);
	//red = _mm512_slli_epi16(red, REDSHIFT16 - 8);
	//red = _mm512_and_si512(red, _redMask);
	red = _mm512_srli_epi16(red, 8);
	red = _mm512_slli_epi16(red, REDSHIFT16);

	//
	// GREEN
	//
	__m512i green12 = _mm512_srli_epi16(srcPixel12, GREENSHIFT16);
	green12 = _mm512_and_si512(green12, greenMask);
	__m512i green34 = _mm512_srli_epi16(srcPixel34, GREENSHIFT16);
	green34 = _mm512_and_si512(green34, greenMask);
	__m512i green13_24 = _mm512_add_epi16(green12, green34);
	__m512i green1234 = simulate_avx512_hadd_epi16(green13_24);
	__m512i green = _mm512_mullo_epi16(green1234, decay63);
	//green = _mm512_srli_epi16(green, 8 - GREENSHIFT16);
	//green = _mm512_and_si512(green, _greenMask);
	green = _mm512_srli_epi16(green, 8);
	green = _mm512_slli_epi16(green, GREENSHIFT16);

	//
	// BLUE
	//
	__m512i blue12 = _mm512_and_si512(srcPixel12, blueMask);
	__m512i blue34 = _mm512_and_si512(srcPixel34, blueMask);
	__m512i blue13_24 = _mm512_add_epi16(blue12, blue34);
	__m512i blue1234 = simulate_avx512_hadd_epi16(blue13_24);
	__m512i blue = _mm512_mullo_epi16(blue1234, decay63);
	blue = _mm512_srli_epi16(blue, 8);

	//
	// Pack final RGB565 values.
	//
	__m512i result =
		_mm512_or_si512(
			_mm512_or_si512(red, green),
			blue);

	__m512i indices = _mm512_set_epi16(
		31, 29, 27, 25, 23, 21, 19, 17, 15, 13, 11, 9, 7, 5, 3, 1, // Odds
		30, 28, 26, 24, 22, 20, 18, 16, 14, 12, 10, 8, 6, 4, 2, 0  // Evens
	);
	__m512i resultPermuted = _mm512_permutexvar_epi16(indices, result);
	__m256i finalPixels = _mm512_castsi512_si256(resultPermuted);
	return finalPixels;
}

// AVX gather/construction
__forceinline __m512i BitCanvas16::Exp11a_BuildPackedDomainVector512(const PIXELMAP* lpTransitionTable, const dword_t destPixelOffset, bool gatherBottomRow)
{
	//
	// First stage:
	// Gather transition-table entries using vector code.
	//
	__m512i byteOffsets =
		_mm512_load_si512(
			reinterpret_cast<const __m512i*>(
				&lpTransitionTable[destPixelOffset]));

	if (gatherBottomRow)
	{
		const dword_t rowOffset = m_dwBufferWidth;
		const __m512i rowOffsetLanes = _mm512_set1_epi32(rowOffset);
		byteOffsets = _mm512_add_epi32(byteOffsets, rowOffsetLanes);
	}

	// Multiply by 2. RGB565 Pixels are 2 bytes wide.
	byteOffsets =
		_mm512_slli_epi32(
			byteOffsets,
			1);      // sizeof(word_t)

	//
	// Second stage:
	// Gather packed DWORDs from the read buffer.
	//
	return _mm512_i32gather_epi32(
		byteOffsets,
		reinterpret_cast<const int*>(
			m_pReadBuffer16),
		1);
}

// AVX512 Adapt pseudo-SIMD to native SIMD
void BitCanvas16::DoDelta_AVX512_experiment11a_Mask(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 packed DWORD lanes
	// (quadruple Exp5's width).
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m512i packedDomainPixel12Lanes =
			Exp11a_BuildPackedDomainVector512(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m512i packedDomainPixel34Lanes =
			Exp11a_BuildPackedDomainVector512(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m256i finalPixels = Exp11a_AVX512_AdaptedPackedDomainMathKernel256_Mask(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm256_store_si256(
			(__m256i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}

// AVX512 Adapt pseudo-SIMD to native SIMD
void BitCanvas16::DoDelta_AVX512_experiment11a_Shift(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 16 packed DWORD lanes
	// (quadruple Exp5's width).
	//
	while (destPixelOffset + 15 < m_dwBufferLength)
	{
		//
		// Gather the Packed-Domain source vectors.
		//
		// packedDomainPixel12Lanes
		//     Source pixels 1 and 2.
		//
		// packedDomainPixel34Lanes
		//     Source pixels 3 and 4.
		//
		// See Exp7b_BuildPackedDomainVector256() for lane layout
		// details.
		//
		__m512i packedDomainPixel12Lanes =
			Exp11a_BuildPackedDomainVector512(
				lpTransitionTable,
				destPixelOffset, false /*gatherBottomRow*/);

		__m512i packedDomainPixel34Lanes =
			Exp11a_BuildPackedDomainVector512(
				lpTransitionTable,
				destPixelOffset, true /*gatherBottomRow*/);

		__m256i finalPixels = Exp11a_AVX512_AdaptedPackedDomainMathKernel256_Shift(packedDomainPixel12Lanes, packedDomainPixel34Lanes);

		_mm256_store_si256(
			(__m256i*)
			& m_pWriteBuffer16[destPixelOffset],
			finalPixels);

		destPixelOffset += 16;
	}

	//
	// Existing scalar tail loop.
	//
	Exp2_ScalarTail(lpTransitionTable, destPixelOffset);
}


/****************************************************************************
 *
 * CopyTo8
 *
 ****************************************************************************/
void    BitCanvas16::CopyTo8(void* lpSurface, const dword_t nDeadSpace)
{
	byte_t* lpSurface2 = (byte_t*)lpSurface;
	word_t* lpBuffer = m_pReadBuffer16;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = (
							r16to32(RFromRGB16(*lpBuffer)) +
							g16to32(GFromRGB16(*lpBuffer)) +
							b16to32(BFromRGB16(*lpBuffer++))
							) / 3;
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}

/****************************************************************************
 *
 * CopyTo16
 *
 ****************************************************************************/
void    BitCanvas16::CopyTo16(void* lpSurface, const dword_t nDeadSpace)
{
	word_t* lpSurface2 = (word_t*)lpSurface;
	word_t* lpBuffer = m_pReadBuffer16;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = *lpBuffer++;
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}

/****************************************************************************
 *
 * CopyTo24
 *
 ****************************************************************************/
void    BitCanvas16::CopyTo24(void* lpSurface, const dword_t nDeadSpace)
{
	byte_t* lpSurface2 = (byte_t*)lpSurface;
	word_t* lpBuffer = m_pReadBuffer16;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = r16to32(RFromRGB16(*lpBuffer));
			*lpSurface2++ = g16to32(GFromRGB16(*lpBuffer));
			*lpSurface2++ = b16to32(BFromRGB16(*lpBuffer++));
		}

		//skip over the cache area
		lpSurface2 += 3 * nDeadSpace;
	}
}

/****************************************************************************
 *
 * CopyTo32
 *
 ****************************************************************************/
void    BitCanvas16::CopyTo32(void* lpSurface, const dword_t nDeadSpace)
{
	dword_t* lpSurface2 = (dword_t*)lpSurface;
	word_t*  lpBuffer = m_pReadBuffer16;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = RGB32(
								r16to32(RFromRGB16(*lpBuffer)),
								g16to32(GFromRGB16(*lpBuffer)),
								b16to32(BFromRGB16(*lpBuffer++))
								);
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}














/****************************************************************************
 ****************************************************************************
 *
 * BitCanvas32
 *
 ****************************************************************************
 ****************************************************************************/

 /****************************************************************************
  *
  * BitCanvas32
  *
  ****************************************************************************/
BitCanvas32::BitCanvas32(const dword_t dwWidth, const dword_t dwHeight, const TWEENDESCRIPTION& td)
	: BitCanvas(dwWidth, dwHeight, 32, td)
{
}


/****************************************************************************
 *
 * PutPixel
 *
 ****************************************************************************/
 //void BitCanvas32::PutPixel(const DWORD x, const DWORD y, const COLORREF color)
 //{
 //    m_pWriteBuffer32[BufferWidth() * y + x] = RGB32( GetRValue(color),
 //                                                     GetGValue(color),
 //                                                     GetBValue(color));
 //}


 /****************************************************************************
  *
  * PutPixel
  *
  ****************************************************************************/
void BitCanvas32::PutPixel(const dword_t pixelOffset, const byte_t color)
{
	m_pWriteBuffer32[pixelOffset] = RGB32(GetRed(color),
		GetGreen(color),
		GetBlue(color));
}


/****************************************************************************
 *
 * PutPixel
 *
 ****************************************************************************/
void BitCanvas32::PutPixel(const dword_t pixelOffset, const word_t pixel_width, const byte_t color)
{
	word_t    i;

	for (i = 0; i < pixel_width; i++)
		m_pWriteBuffer32[pixelOffset + i] = RGB32(GetRed(color),
			GetGreen(color),
			GetBlue(color));
}


/****************************************************************************
 *
 * GetPixel
 *
 ****************************************************************************/
dword_t BitCanvas32::GetPixel(const dword_t pixelOffset)
{
	return m_pReadBuffer32[pixelOffset];
}

// DISPATCH:
void BitCanvas32::DoDelta_cpp(const PIXELMAP* lpTransitionTable)
{
	DoDelta_cpp_BASELINE(lpTransitionTable);
}

#ifdef USE_MMX_INTRINSICS
void BitCanvas32::DoDelta_x86(const PIXELMAP* lpTransitionTable)
{
	// Leaving this in the "wrong" layer because MMX is virtually guaranteed for x86 today
	DoDelta_MMX_Intrinsics(lpTransitionTable);
}
#endif

#ifdef USE_MMX_ASSEMBLY
void BitCanvas32::DoDelta_MMX(const PIXELMAP* lpTransitionTable)
{
	DoDelta_MMX_Assembly(lpTransitionTable);
}
#endif

void BitCanvas32::DoDelta_SSE2(const PIXELMAP* lpTransitionTable)
{
	DoDelta_SSE2_experiment0human3(lpTransitionTable);
}

void BitCanvas32::DoDelta_AVX512(const PIXELMAP* lpTransitionTable)
{
	DoDelta_AVX512_experiment211c(lpTransitionTable);
}

// IMPLEMENTATIONS:

/****************************************************************************
 * @brief This is a baseline/reference implementation of the straightforward
 * algorithm for 32bit color, unoptimized, other than compiler optimizations.
 *
 * IMPORTANT: This is also the DEFAULT for 32bit color! (NOT DoDelta_x86)
 * This is the implementation used if the processor doesn't support MMX.
 *
 * pre: delta fields are precalculated
 *
 ****************************************************************************/
void BitCanvas32::DoDelta_cpp_BASELINE(const PIXELMAP* lpTransitionTable)
{
	dword_t    pixelOffset = 0;
	dword_t    width;
	dword_t    height;
	dword_t    p1, p2, p3, p4;
	dword_t    pixel, pixel3;

	for (height = 0; height < m_dwBufferHeight; height++)
	{
		for (width = 0; width < m_dwBufferWidth; width++)
		{
			pixel = lpTransitionTable[pixelOffset];
			pixel3 = pixel + m_dwBufferWidth;
			p1 = m_pReadBuffer32[pixel];
			p2 = m_pReadBuffer32[pixel + 1];
			p3 = m_pReadBuffer32[pixel3];
			p4 = m_pReadBuffer32[pixel3 + 1];

			m_pWriteBuffer32[pixelOffset] =
				RGB32(
					((RFromRGB32(p1) + RFromRGB32(p2) + RFromRGB32(p3) + RFromRGB32(p4)) DECAY32),
					((GFromRGB32(p1) + GFromRGB32(p2) + GFromRGB32(p3) + GFromRGB32(p4)) DECAY32),
					((BFromRGB32(p1) + BFromRGB32(p2) + BFromRGB32(p3) + BFromRGB32(p4)) DECAY32)
				);
			pixelOffset++;
		}
	}
}


// SIMD Experiment Lineage
//
// -- Initial experiments before deciding on a numbering scheme:
//
// Exp0_AI     = 1-pixel SSE2 PackedPair reference, proof-of-concept (AI Assisted)
// Exp0_Human  = 1-pixel SSE2 PackedPair reference, human generated, simplified (Human Generated)
// Exp0_Human2 = 2-pixel SSE2 PackedPair, human generated, applying learnings from the Exp203 line
// Take what I learned from the Exp203 line, especially Exp203f_e_loc_p3, and apply it to the Exp0_Human line.
// Exp0_Human3 = 2-pixel SSE2 PackedPair, human generated, found code we didn't need to execute.
//
// -- Newer Experiments AFTER investigating BitCanvas16 and BitCanvas8:
//
// Exp200a = 4-pixel SSE2 Traditional Arithmetic investigation (baseline) (Human Generated) FAILED VALIDATION, ABANDONED
//
// Exp201a = 2-pixel SSE2 PackedPair, load via four 32-bit Scalar memory reads (Human Generated)
// Exp201b = 2-pixel SSE2 PackedPair, load via two 64-bit Scalar memory reads (Human Generated)
//
// Exp202a = 4-pixel SSE2 Traditional (AI Assisted)
//
// Exp203a = 2-pixel SSE2 PackedPair, load via four 32-bit Scalar memory reads (AI Assisted)
// Exp203b = 2-pixel SSE2 PackedPair, load via two 64-bit Scalar memory reads (_mm_set_epi64x)
// Exp203c = 2-pixel SSE2 PackedPair, load via two 64-bit Vector memory reads (_mm_loadl_epi64/_mm_or_si128/_mm_slli_si128)
// Exp203d = 2-pixel SSE2 PackedPair, load PackedPairs inline so no Gather packing overhead, gather/arithmetic fusion (_mm_loadl_epi64)
// Exp203e = 2-pixel SSE2 PackedPair, arithmetic reordering, Exp203d but with each pixelA completed before processing pixelB
//
// Exp203f_d = 2-pixel SSE2 Exp203d with TWO 32bit memory writes
// Exp203f_e = 2-pixel SSE2 Exp203e with TWO 32bit memory writes
// Exp203f_d_local = 2-pixel SSE2 Exp203f_d with ALL member variable accesses cached in local variables (competitive with Exp0_H)
// Exp203f_e_local = 2-pixel SSE2 Exp203f_e with ALL member variable accesses cached in local variables (competitive with Exp0_H)
// Exp203f_d_loc_p = 2-pixel SSE2 Exp203f_d_local + Pointer-Based Iteration (competitive with Exp0_H)
// Exp203f_e_loc_p = 2-pixel SSE2 Exp203f_e_local + Pointer-Based Iteration (competitive with Exp0_H)
// Exp203f_e_loc_p2= 1-pixel SSE2 variant of Exp203f_e_loc_p (competitive with Exp0_H)
// Exp203f_d_loc_p3= 2-pixel SSE2 Exp203f_d_loc_p + FULL Pointer-Based Iteration (BETTER than Exp0_H)
// Exp203f_e_loc_p3= 2-pixel SSE2 Exp203f_e_loc_p + FULL Pointer-Based Iteration (BETTER than Exp0_H)
// Exp203f_e_loc_p4= 1-pixel SSE2 variant of Exp203f_e_loc_p3 (better than Exp0_H; slower than Exp203f_e_loc_p3)
//
// Exp204a = 2-pixel AVX2 PackedPair, Exp0_H2 but with AVX Vector Gather, widened to use the full Arithmetic width
// Exp204b = 4-pixel AVX2 PackedPair, Exp204a but using the full Gather width, and then shuffle registers to perform Arithmetic twice (Exp0_Human2 style arithmetic)
// Exp204c = 4-pixel AVX2 PackedPair, Exp204b but with `_mm256_mulhi_epu16` instead of the multiply/shift decay sequence (Exp0_Human3 style arithmetic)
// Exp204d = 2-pixel AVX2 PackedPair, Exp209b but with 1 AVX2 Vector Gather for both the top/bottom PackedPairs (Exp0_Human3 style arithmetic). (some scalar math for transition-table)
// Exp204e = 2-pixel AVX2 PackedPair, Exp209b but with 1 AVX2 Vector Gather for both the top/bottom PackedPairs (Exp0_Human3 style arithmetic). (Exp204d with PURE SIMD transition-table)
//
// -- Arithmetic Variants
// Exp205a = 5-pixel AVX512 PackedPair MaddVariant (competitive with Exp0_H)
// Gather Utilization: 62.5% (5/8)
// Proof of Concept, 5-pixels per stage allows us to maximize Arithmetic utilization
// Deliberately discarding the unused Gather, since AVX Gather forces us to read a certain number of bytes.
//
// Exp205b = SKIPPED or rather PROMOTED SlidingWindow3StageVariant to the Exp206 line
// Exp205c `_mm512_mulhi_epu16` (SKIPPED -- improves perf; investigated in Exp0_Human3,Exp209cx3,Exp210cx3)
// Exp205d = 5-pixel AVX512 PackedPair AddVariant (OBSOLETE -- investigated as Exp210f)
// Exp205e = 5-pixel AVX512 PackedPair HaddVariant (OBSOLETE -- _mm512_hadd_epi16 does not exist; MADD is the horizontal-add option)
//
// -- Gather Utilization Variants
// Exp206a = 5-pixel AVX512 PackedPair SlidingWindow3StageVariant (unrolled 15-pixels per iteration; 5 per stage)
// Gather Utilization: 93.75% (15/16)
// 5-pixels per stage allows us to maximize Arithmetic utilization
// The cost is lower Gather Utilization (but the 3 stages allows increasing Gather Utilization from 62.5% to 93.75%)
// NOTE: This is the first 3 stages of the 8 Stage Variant.
//
// Exp207a = 4-pixel AVX512 PackedPair SlidingWindow2StageVariant (unrolled 8-pixels per iteration; 4 per stage)
// Gather Utilization: 100% (8/8)
// 4-pixels per stage allows us to save the carry in ONE register. (experiment with/without packing into one register)
// The cost is lower Arithmetic utilization
//
// Exp207b = 4-pixel AVX512 PackedPair SlidingWindow2StageVariant,
// alternate created by widening DoDelta_AVX2_experiment204b
//
// Exp208a = 5-pixel AVX512 PackedPair SlidingWindow8StageVariant (unrolled 40-pixels per iteration; 5 per stage)
// Gather Utilization: 100% (40/40)
// 5-pixels per stage allows us to maximize Arithmetic utilization
// The 8 stages allows us to achieve 100% Gather Utilization at the same time.
// The only cost is increased instruction count.
//
// -- Scalar Gather experiments -- Is AVX Gather the source of the high-variance??? --
// Exp209a = 2-pixel AVX2 PackedPair, human generated, naive straightforward widening of Exp0_Human3
// Exp209b = 2-pixel AVX2 PackedPair, human generated, increase Arithmetic utilization
// Exp209cx3 = 2-pixel AVX2 PackedPair, human generated, comparing 3 micro optimizations:
//		TT read: two scalar 32bit reads vs one scalar 64bit read vs SIMD read
//		PP read: C++ 64bit PackedPair read vs SIMD PackedPair read
//		Pixel unpacking: TWO calls to _mm256_set_epi64x, vs use _mm256_set_epi64x once, and _mm256_unpacklo_epi8/_mm256_unpackhi_epi8
// Exp210a = 2-pixel AVX512 PackedPair, human generated, naive straightforward widening of Exp0_Human3
// Exp210b = 4-pixel AVX512 PackedPair, human generated, increase Arithmetic utilization
// Exp210cx3 = 4-pixel AVX512 PackedPair, human generated, comparing 3 micro optimizations (same as Exp209cx3)
// Exp210d = 5-pixel AVX512 PackedPair, human generated, Scalar Gather (winners from Exp210cx3) + Bytewise Permute + MADD
// Exp210e = 4-pixel AVX512 PackedPair, human generated, Scalar Gather (winners from Exp210cx3) + Bytewise Permute + MADD
// Exp210f = 4-pixel AVX512 PackedPair, human generated, Scalar Gather (winners from Exp210cx3) + Bytewise Permute + ADD
// Exp210g = 4-pixel AVX512 PackedPair, human generated, Exp210f but Remove load-side Bytewise-Permute (Keep ADD Arithmetic)
// Exp210h = 4-pixel AVX512 PackedPair, human generated, Exp210f but Remove load-side and store-side Bytewise-Permutes (Keep ADD Arithmetic)
//
// Exp211a = 4-pixel AVX512 PackedPair, human generated, Take the winner from Exp210e/210f/210g/210h, but use Vector Gather (baseline).
// Exp211b = 4-pixel AVX512 PackedPair, human generated, Take the winner from Exp210e/210f/210g/210h, but use Vector Gather (Increase Gather Utilization).
// Exp211c = 4-pixel AVX512 PackedPair, human generated, Exp204e-style immediate-consumption Vector Gather + Bytewise-Permute + ADD (first clear AVX512 Gather win)
// Exp211d = 5-pixel AVX512 PackedPair SlidingWindow3StageVariant (unrolled 15-pixels per iteration; 5 per stage) adaptation of Exp211c
// Exp211e = 5-pixel AVX512 PackedPair SlidingWindow8StageVariant (unrolled 40-pixels per iteration; 5 per stage) adaptation of Exp211c (ABANDONED)
//
// If Bytewise-Permute is faster than unpack and/or packus, then it MIGHT be faster to use Bytewise-Permute ADD and packus (or unpack, ADD, and Bytewise-Permute the result).
//
// NOTE: The pixel number is always the OUTPUT or THROUGHPUT

//Exp204b = AVX2 Vector Gather, Exp0_Human2 style arithmetic.
//Exp204c = AVX2 Vector Gather, Exp0_Human3 style arithmetic.
//Exp204d = Exp209b but with one AVX2 Vector Gather (combine benefits of both lines).
//Exp209b = AVX2 Scalar Gather, Exp0_Human3 style arithmetic. Significantly faster than Exp204b.


/*

So, now I have so many directions to investigate, it's a little overwhelming.

I want to try Exp201c, which is basically Exp201b with
`pixels_12 = _mm256_zextsi128_si256(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel]))));`
instead of
`uint64_t pairA = *reinterpret_cast<uint64_t*>(&m_pReadBuffer32[pA12_34]);`

And then try Exp209 and Exp210 with wider arithmetic (which requires more gathering,
but keep it scalar, not the AVX Gather that requires gathring so much data).
Start with doing the same amount of Gather work as `Exp0_Human3` but perform the Arithmetic in **one stage**,
which costs the SAME Gather cost as `Exp0_Human3`, but parallelizes the Arithmetic.
Don't go for full width, just double the Arithemetic throughput. We can try 3x or 4x later.
For now, prove that parallelization doesn't kill performance.


"That makes me wonder whether there's a cheaper route from: final_pixel to: low 32 bits"
Right, which I'm not sure there is, BUT the widening idea would sortof fit here, because
it would mean fewer reduction steps to get to a value that can be written to memory.
Wait, other code I used `memcpy(pWrite, &result8, 20);` which directly uses the value,
so it might be worth comparing to see if that's faster than the cast to a 32bit value?


Hypothesis: Bytewise-Permute with the same index used for MORE THAN HALF the values, does that cause unreliable speed?
I have a hypothesis that was not verified with that code...
because all the even bytes are indexed **twice** in the mask,
there was no single index used for more than half the values.
If the `_mm512_permutexvar_epi8` operation is unreliable when
using the same index value MANY times, then that could theoretically
explain why the 32bit experiments performed so differently. At least
the 8bit experiment doesn't disprove this, and it was either consistent
enough to not arouse suspicion, or.... it is still possible
I may not have run it enough times to see the wild divergence.
The only thing for certain is that I did not disprove the hypothesis
that reusing the same value a LOT may cause reliability issues w.r.t. execution speed.


`memcpy(pWrite, &finalPixels, 16);` to `_mm_storeu_si128(reinterpret_cast<__m128i*>(pWrite), finalPixels);`

`_mm512_permutexvar_epi8` -- Bytewise-Permute-with-many-repeated-indices Test Exp205b and/or Exp206b

Later, I may want to play "what is different between Exp104b and Exp205a/Exp206a/Exp208a."


High-variance, what are the commonalities between volatile/high-variance implementations? What is different between repro and non-repro?

AVX512                         -- yes, this is common to **ALL** volatile impl; though there are stable/consistent AVX512 implementations (necessary but not sufficient?)
SlidingWindowXStageVariant     -- no. This is common between almost all volatile impl, AND not used by unaffected/consistent impl. (necessary? No, _mm512_permutex2var_epi64 is not used in Exp205a)
Vector Gather                  -- no, not a strict requirement, but ALL volatile experiments do use this (same set as SlidingWindowXStageVariant). Zero Scalar Gather experiments exhibit this volatility... but they're generally gathering less data.
Bytewise-Permute-with-many-repeated-indices -- NO, but this is interesting, and provides a difference from the BitCanvas8, but is also different from Exp207a and Exp207b
memcpy                         -- NO; yes _was_ common to all volatile tests, but switching to _mm_storeu_si128 didn't fix it; therefore NO not common, but may contribute
5-pixel Store                  -- No, in that it's not required to repro, but every experiment using a 5-pixel Store DOES repro (those exps use memcpy).
_mm512_permutexvar_epi8        -- no not common, and used by one BitCanvas8, BytewisePermute is only possible with AVX512 (sufficient but not necessary?)
5-pixel PackedPair Math        -- no not a commonality, BUT YES ALL 5PPP impl are affected... 5PPP is ONLY possible with BytewisePermute, which is why I suspect, even though...
4-pixel PackedPair Math        -- ...some 4PPP impl are affected too Exp207a and Exp207b, which would indicate that 5PPP is not a requirement to repro
PackedPair Gather              -- yes, but also used by stable/consistent experiments, so unlikely to be a primary factor (though anything could be a contributing factor if it interacts with other instructions in a weird way).
Read pattern defeats prediction-- Repeating Discarded Gather Data? Like could we be messing up fetch prediction? No, even Exp208a which doesn't discard data, is volatile.

*/

/****************************************************************************

BitCanvas32::DoDelta SIMD Experiments and Benchmark Notes
=========================================================

Motivation
----------

The goal of these experiments is to determine whether SIMD can
outperform the existing MMX implementation:

		BitCanvas32::DoDelta_MMX_Assembly()

	while remaining bit-for-bit equivalent to the baseline algorithm.


Benchmark Results
-----------------

20,000 iteration benchmark:

Scalar reference implementations:

		CPP Baseline           ~20.7 - 24.3 sec

	SIMD experiments:

		MMX Intrinsics         ~11.1 - 11.3 sec
		SSE2   Exp202a         ~ 9.6 -  9.8 sec
		SSE2   Exp201a         ~ 8.6 -  8.9 sec
		MMX Assembly           ~ 8.5 -  8.7 sec
		SSE2   Exp203a         ~ 8.2 -  8.4 sec
		SSE2   Exp203c         ~ 7.7 -  7.9 sec
		SSE2   Exp0_AI_GEN     ~ 7.6 -  7.9 sec
		SSE2   Exp201b         ~ 7.6 -  7.9 sec
		SSE2   Exp203b         ~ 7.4 -  7.7 sec
		SSE2   Exp203f_e       ~ 7.5 -  7.7 sec
		SSE2   Exp203e         ~ 7.0 -  7.2 sec
		SSE2   Exp203d         ~ 6.9 -  7.2 sec
		AVX512 Exp210a         ~ 6.4 -  6.9 sec
		SSE2   Exp203f_d       ~ 6.3 -  6.6 sec

		SSE2   Exp203f_e_loc_p2~ 6.2 -  6.5 sec
		SSE2   Exp203f_e_loc_p ~ 6.1 -  6.4 sec
		SSE2   Exp203f_d_loc_p ~ 6.1 -  6.2 sec
		SSE2   Exp203f_e_local ~ 5.9 -  6.1 sec
		SSE2   Exp203f_d_local ~ 5.7 -  5.8 sec
		SSE2   Exp0_Human      ~ 5.7 -  6.2 sec
		SSE2   Exp203f_e_loc_p4~ 5.5 -  5.9 sec
		SSE2   Exp203f_d_loc_p3~ 5.5 -  5.6 sec
		SSE2   Exp203f_e_loc_p3~ 5.4 -  5.7 sec
		AVX512 Exp210b         ~ 5.3 -  6.2 sec
		AVX2   Exp209a         ~ 5.0 -  5.8 sec
		AVX512 Exp210d         ~ 5.0 -  5.3 sec
		SSE2   Exp0_Human2     ~ 4.9 -  5.6 sec
		AVX2   Exp209cx3       ~ 4.7 -  5.5 sec (three micro optimizations)
		AVX512 Exp210cx3       ~ 4.4 -  5.4 sec (three micro optimizations 4.5-5.4)
		AVX2   Exp209b         ~ 4.5 -  5.2 sec
		SSE2   Exp0_Human3     ~ 4.3 -  5.6 sec (if outliers excluded: 4.9-5.1? No it's consistently hitting 4.3-4.4)
		AVX512 Exp210e         ~ 4.3 -  4.6 sec (one time achieved 4.0; one time achieved 4.1; one time achieved 4.2)
		AVX512 Exp210f         ~ 4.2 -  4.5 sec
		AVX512 Exp210g         ~ 4.2 -  4.5 sec

	SIMD + Vector Gatherer Experiments:
		AVX2   Exp204d         ~79.4 sec
		AVX2   Exp204a         ~ 6.1 -  6.6 sec
		AVX2   Exp204b         ~ 5.8 -  7.1 sec (yes, this is duplicated, as it started benchmarking slower)
		AVX512 Exp207b         ~ 5.8 -  6.2 sec (outliers excluded)
		AVX512 Exp206b         ~ 5.7 -  6.1 sec (outliers excluded)
		AVX512 Exp207a         ~ 5.7 -  6.1 sec (outliers excluded)
		AVX2   Exp204c         ~ 5.5 -  6.7 sec
		AVX2   Exp204e         ~ 5.5 -  6.5 sec
		AVX512 Exp205a         ~ 5.5 -  6.1 sec (outliers excluded)
		AVX512 Exp206a         ~ 5.5 -  5.9 sec (outliers excluded) (was Exp205b)
		AVX512 Exp206c         ~ 5.4 -  5.9 sec (outliers excluded)
		AVX512 Exp208a         ~ 5.4 -  5.8 sec (outliers excluded)
		AVX2   Exp204b         ~ 5.2 -  5.9 sec
		AVX512 Exp211b         ~ 4.6 -  5.6 sec (outliers excluded? 4.6 twice; 4.1 once; 3.6 twice)
		AVX512 Exp211d         ~ 4.4 -  5.0 sec (4.1 once)
		AVX512 Exp211c         ~ 3.8 -  4.3 sec (4.5 once; 3.5 once; 3.7 twice)

	Possibly explained HIGH-VARIANCE Experiments (FULL OBSERVED RANGE):
		AVX512 Exp205a         ~ 4.8 -  6.1 sec
		AVX512 Exp207a         ~ 4.7 -  6.1 sec
		AVX512 Exp207b         ~ 4.6 -  6.2 sec
		AVX512 Exp208a         ~ 4.4 -  5.8 sec
		AVX512 Exp206b         ~ 4.5 -  6.1 sec
		AVX512 Exp206c         ~ 4.3 -  5.9 sec
		AVX512 Exp206a         ~ 4.0 -  5.9 sec (was Exp205b)
		AVX512 Exp211b         ~ 3.6 -  5.6 sec

		NOTE:
			Several AVX512 experiments exhibit
			unusually high run-to-run variation.

			The benchmark ranges shown in the
			main SIMD + Vector Gather section
			exclude unusually fast outlier runs
			and are intended to represent
			typical observed performance.

			The Full Observed Range section
			preserves the complete benchmark
			distribution, including unusually
			fast results.

			At present, the cause of this volatility
			is thought to be caused by the way two
			Vector Gather instructions are called,
			alternating between top row and bottom
			row of pixels.
			Exp211d demonstrates that if we interleave
			the top row and bottom row in the same gather
			instruction, then the unusual high-variance
			seems to disappear.

		What do they share?
			AVX512 Vector Gather 8 PackedPair (yes) Specifically, repeatedly gathering twice, alternating where pixels are read from (top/bottom row).
			PackedPair Gather (yes)
			5-pixel Arithmetic layout (no)
			Bytewise Permute (no)

		Theory:
			AVX512 implementations that
			alternate between separate top
			and bottom Vector Gather streams
			exhibit high benchmark variance.

			AVX512 implementations that
			Gather top and bottom PackedPairs
			together into a single gather
			operation appear substantially
			more stable.

Experiment Summary
------------------

[HISTORICAL EXPERIMENTS]

HistExp2000_cpp_BASELINE:

		Intentionally, naively reading/writing 8bit pixel values
		to provide a baseline to measure experiments against.

HistExp2000_MMX_Intrinsics:

		Faster than the cpp_BASELINE

HistExp2000_MMX_Assembly:

		Hand-coded MMX assembly, faster than HistExp2000_MMX_Intrinsics


[MODERN EXPERIMENTS]

Exp0ai:
Exp0_AI:
		Initial attempt using AI to generate a first iteration.
		Initial SSE2 Port (AI) -- First SSE2 version
		created during the BitCanvas32
		investigation.

	Result:
		Validation failed. (but looks very close to correct)
		Significantly faster than the MMX Assembly.

Exp0human:
Exp0_Human:
		Initial attempt at a naive/simplified implementation of the MMX approach, using SSE2 intrinsics.
		Initial SSE2 Port (Human) -- Independent
		SSE2 implementation based on the original
		MMX algorithm.

	Result:
		Significantly faster than Exp0ai.

Exp0_Human2:
		Optimized PackedPair SSE2 Port --
		Revisit Exp0_Human and apply lessons
		learned from the Exp203 lineage, including
		cached locals, pointer-based iteration,
		reduced bookkeeping, improved variable
		lifetime management, and loop duplication.

	Result:
		Significant improvement over Exp0_Human.
		Slightly faster faster than Exp203f_e_loc_p3.

		Demonstrated that scalar code
		generation can have a measurable
		impact on SIMD performance even
		when the SIMD Arithmetic itself
		remains largely unchanged.

	Lessons learned:
		1. PackedPair remains effective at 32-bit.
		2. 64-bit reads matter.
		3. Separate stores beat combining results.
		4. Cached locals matter.
		5. Pointer iteration matters.
		6. Scalar register pressure/codegen matters.
		7. Validation tests matter.

Exp0_Human3:
	When attempting to port Exp0_Human2 to
	AVX2/AVX512 for Exp209a and Exp210a,
	I discovered operations that were
	unnecessary or could be performed
	more efficiently.

	- Removed unnecessary _mm_move_epi64.
	- Replaced decay multiply/shift with
	  _mm_mulhi_epu16.

	Both changes were independently
	validated before being combined.

	Result:
		Clear improvement over Exp0_Human2.

Exp200_BASELINE:
		SSE2 Traditional Arithmetic (reference)

	Result:
		Slower than MMX_BASELINE.

Exp200a:
		Traditional Arithmetic Baseline -- First
		attempt at a fully-parallel Traditional
		BitCanvas32 SSE2 implementation.

	Result:
		Validation failed. ABANDONED
		Served as a reference implementation
		for later Traditional experiments.

Exp201a:
		PackedPair Arithmetic Baseline -- First
		attempt at a fully-parallel PackedPair
		BitCanvas32 SSE2 implementation.

	Result:
		Validation passed after correcting
		final pixel packing.

Exp201b:
		64-bit PackedPair Gather -- Replace two
		adjacent 32-bit reads with a single
		64-bit read per PackedPair.

	Result:
		Significant Gather improvement over Exp201a.

Exp202a:
		Independent Traditional Implementation --
		Fresh Traditional Arithmetic implementation
		created independently from Exp200a.

	Result:
		Traditional remained uncompetitive.

Exp203a:
		Independent PackedPair Implementation --
		Fresh PackedPair Arithmetic implementation
		created independently from Exp201a.

	Result:
		Validation passed after correcting
		final pixel packing.
		Slightly faster than the original MMX Assembly.

Exp203b:
		Independent PackedPair + 64-bit Gather --
		Apply the Exp201b gather improvement to
		the Exp203 lineage.

	Result:
		Slightly faster than Exp203a.

Exp203c:
		Alternate 64-bit Gather Construction --
		Replace packed 64-bit construction with
		_mm_loadl_epi64 based loading.

	Result:
		Slightly slower than Exp203b.

Exp203d:
		Gather/Arithmetic Fusion -- Eliminate the
		temporary PackedPair vector and perform
		Arithmetic directly on loaded PackedPairs.

	Result:
		Clear improvement over Exp203b.

Exp203e:
		Arithmetic Reordering -- Reorganize pixelA
		and pixelB processing in an attempt to
		reduce register pressure.

	Result:
		No clear improvement over Exp203d.

Exp203f_d:
		Separate Stores -- Replace the combined
		64-bit output path with two independent
		32-bit stores.

	Result:
		Significant improvement over Exp203d.

Exp203f_d_local:
		Cached Locals + Separate Stores --
		Cache frequently-used member variables
		in local variables.

	Result:
		Further improvement over Exp203f_d.
		Performance became competitive
		with Exp0_Human.

Exp203f_e:
		Separate Stores + Arithmetic Reordering --
		Apply independent pixel stores to the
		Exp203e lineage.

	Result:
		No improvement observed.
		Slower than Exp203f_d.

Exp203f_e_local:
		Cached Locals + Arithmetic Reordering --
		Cache all frequently-used member variables
		in local variables.

	Result:
		Large improvement over Exp203f_e.
		Performance became competitive
		with Exp0_Human.

Exp203f_d_loc_p:
		Pointer-Based Iteration -- Replace index-
		based loop control with pointer increments
		while retaining Exp203f_d structure.

	Result:
		Performance remained comparable
		to Exp203f_d_local.

Exp203f_e_loc_p:
		Pointer-Based Iteration + Arithmetic
		Reordering -- Apply pointer-based loop
		control to the Exp203f_e_local lineage.

	Result:
		Performance remained comparable
		to Exp203f_e_local.

Exp203f_e_loc_p2:
		Single-Pixel Pointer Variant -- Apply
		pointer-based loop control while processing
		a single output pixel per iteration.

	Result:
		No measurable advantage observed.
		Performance remained comparable
		to Exp203f_e_local.

Exp203f_d_loc_p3:
		Full Pointer Conversion -- Replace index-
		based loop control and offset calculations
		with direct pointer iteration.

	Result:
		Clear improvement over previous
		Exp203f_d variants.
		Slightly outperformed Exp0_Human.

Exp203f_e_loc_p3:
		Full Pointer Conversion + Arithmetic
		Reordering -- Apply direct pointer
		iteration to the Exp203f_e lineage.

	Result:
		Clear improvement over previous
		Exp203f_e variants.
		Current Exp203 lineage leader.

Exp203f_e_loc_p4:
		Single-Pixel Full Pointer Variant --
		Combine direct pointer iteration with
		single-pixel processing.

	Result:
		Performance remained competitive,
		but no advantage over p3 variants
		was observed.

Exp204a:
		AVX2 Gather Baseline --
		Scale the Exp0_Human2 PackedPair
		strategy to AVX2 using 64-bit AVX
		Gather operations.

		Gather four PackedPairs using AVX2,
		but only process two.

		AVX Gather requires reading a larger
		working set than is required by the
		Exp0_Human2 Arithmetic stage.

		The concern is whether processing all
		gathered data would increase register
		pressure and reduce throughput.

		This experiment intentionally discards
		half the gathered data to minimize
		live values and provide a baseline
		comparison.

	Result:
		Performed worse than the SSE2 leader Exp0_Human2.

Exp204b:
		AVX2 Gather Full-Width --
		Reuse the Exp204a Gather stage,
		processing all gathered PackedPairs.

	Result:
		Achieved performance parity with Exp0_Human2.

		Recovered nearly all lost performance from Exp204a.

Exp204c:
	Follow-up to Exp204b.

	Replace two pre-PackUS permute
	operations with a single post-PackUS
	permute operation.

	Replace the multiply/shift decay sequence
	with one _mm256_mulhi_epu16 operation.

	Result:
		Slightly faster than Exp204b.

		Did not recover parity with the
		Exp0_Human lineage.

Exp204d:
	Basically Exp209b with AVX2 Vector Gather
	(using some scalar instructions	to build the
	Gather vector from the transition-table).

	Combine the best of:
		Exp204  (Vector Gather)
		Exp209  (Dense Arithmetic)
		Exp0_Human3 (Immediate consumption, less work)

	Motivation:
		The current leading implementation
		(Exp209b) uses Scalar Gather.

		Can Vector Gather improve upon the
		current leading implementation?

	Result:
		Failed implementation.

		Performance was catastrophically
		worse than all other implementations,
		regardless of SIMD or scalar instructions.

		Compiler generated pathological
		code from the extract/rebuild pattern.

		Approach abandoned in favor of Exp204e.

Exp204e:
	Basically Exp209b with AVX2 Vector Gather
	(using only SIMD instructions to build the
	Gather vector from the transition-table).

	Combine the best of:
		Exp204  (Vector Gather)
		Exp209  (Dense Arithmetic)
		Exp0_Human3 (Immediate consumption, less work)

	Motivation:
		The current leading implementation
		(Exp209b) uses Scalar Gather.

		Can Vector Gather improve upon the
		current leading implementation?

	Result:
		Performance is respectable,
		competitive with Exp204c, though
		not competitive with Exp209b.

		Suggests AVX2 Vector Gather of
		64-bit PackedPairs remains less effective
		than the current Scalar Gather approach.

Exp205a: hi-variance
		AVX512 MaddVariant --
		Use AVX512 Bytewise Permute to
		transform gathered pixel data
		directly into Arithmetic lanes.

		Process 20 source pixels
		(10 pixels per source vector)
		producing 5 output pixels.

		Gather eight PackedPairs and use
		only the first five. The remaining
		three PackedPairs are discarded.

		Uses Bytewise Permute to construct
		the Arithmetic working set directly,
		eliminating the separate unpacking
		stage used by previous experiments.

		Uses _mm512_madd_epi16() for
		horizontal reduction.

	Result:
		Achieved performance parity with Exp204b.

		Remained slightly slower than
		Exp0_Human2 despite	discarding 3/8
		of gathered PackedPairs.

Exp206a: hi-variance (was Exp205b)
	SlidingWindow3StageVariant.

	Increase Gather utilization from
	62.5% (5/8) to 93.75% (15/16)
	using a repeating 3-stage cycle.

	Result:
		Competitive with Exp205a.
		Usually slower than Exp0_Human2.

		No obvious register-spill disaster
		observed in generated assembly.

Exp206b: hi-variance
	Investigate whether AVX512
	Bytewise Permute exhibits unusual
	performance when the same source
	byte is referenced many times.

	Replace repeated indices with
	unique indices and use an AND-mask
	to force unwanted bytes to zero.

	Result:
		No meaningful change in the
		observed volatility.

		Slightly slower as expected due
		to the additional AND operation.

Exp206c: hi-variance
	Follow-up to Exp206b.

	Distribute known-zero source bytes
	across unused output positions to
	avoid both repeated index usage and
	the additional AND-mask operation.

	Index reuse is limited to 2 or fewer
	to match BitCanvas8 Exp104b (which
	does not exhibit the high-variance issue).

	Result:
		No meaningful change in the
		observed volatility.

		Similar performance to Exp206a.

Exp207a: hi-variance
	SlidingWindow2StageVariant.

	Gather 8 PackedPairs and process
	them in two 4-PackedPair stages.

	Achieves 100% Gather utilization
	while reducing Arithmetic
	utilization and carry complexity.

	Result:
		Performance similar to the
		other SlidingWindow variants.

Exp207b: hi-variance
	SlidingWindow2StageVariant

	Alternative implementation of
	Exp207a.

	Derived by widening the Exp204b
	Arithmetic approach rather than
	adapting the Exp206a pipeline.

	Result:
		Performance similar to
		Exp207a.

Exp208a: hi-variance
	SlidingWindow8StageVariant.

	Extend the Exp206a concept to a
	complete 40-pixel repeating cycle.

	Achieves both:
		100% Gather utilization
		100% PackedPair utilization

	by eliminating all discarded
	Gather data.

	Result:
		Performance similar to
		Exp206a despite additional
		bookkeeping.

Exp209a:
	Investigate AVX2 instructions
	without AVX Vector Gather.

	Retain Scalar Gather and the
	Exp0_Human3 processing model while
	replacing SSE2 Arithmetic with AVX2
	equivalents.

	Result:
		Consistent benchmark behavior (NOT hi-variance).

		Faster than Exp204a but slower
		than Exp0_Human2/Exp0_Human3.

Exp209b:
	Apply the Exp204a -> Exp204b lesson:
	Increase Arithmetic utilization.

	Retain Scalar Gather while processing
	two Exp0_Human3 Arithmetic operations
	in parallel using a single AVX2
	Arithmetic pipeline.

	Result:
		Clear improvement over Exp209a.

		Competitive with Exp0_Human3.

		Demonstrates that increased
		Arithmetic utilization can offset
		the additional Gather cost.

Exp209cx3:
	Test several micro-optimization ideas
	on top of Exp209b.

	Investigated:

		- Transition-table read:
		  two scalar 32-bit reads vs
		  one scalar 64-bit read.

		- PackedPair read:
		  C++ 64-bit reads vs
		  SIMD PackedPair loads.

		- Pixel unpacking:
		  two _mm256_set_epi64x calls vs
		  one _mm256_set_epi64x followed by
		  _mm256_unpacklo_epi8 /
		  _mm256_unpackhi_epi8.

	Result:
		No clear winner emerged.

		Some variants occasionally
		benchmarked faster, but none
		produced a consistent or
		compelling improvement.

		The simpler Exp209b
		implementation remains the
		preferred baseline.

		The tested ideas were retained
		for possible future investigation.

Exp210a:
	Investigate AVX512 instructions
	without AVX Vector Gather.

	Retain Scalar Gather and the
	Exp0_Human3 processing model while
	replacing SSE2 Arithmetic with AVX512
	equivalents.

	Result:
		Consistent benchmark behavior (NOT hi-variance).

		Slower than the current Human
		lineage implementations.

Exp210b:
	Increase Arithmetic utilization.

	Retain the Exp210a Scalar Gather
	approach while processing four
	Exp0_Human3 Arithmetic operations in
	parallel using a single AVX512
	Arithmetic pipeline.

	Result:
		Clear improvement over Exp210a.

		Demonstrates that increased
		Arithmetic utilization improves
		performance in the AVX512 Scalar
		Gather line, consistent with the
		results observed in Exp209b.

		Competitive with Exp0_Human, but
		not yet competitive with the
		current leading implementations
		like Exp0_Human3.

Exp210cx3:
	Test several micro-optimization ideas
	on top of Exp210b.

	Investigated:

		- Transition-table read:
		  32-bit scalar vs
		  64-bit scalar vs
		  128-bit SIMD loading.

		- PackedPair read:
		  C++ 64-bit reads vs
		  SIMD PackedPair loads.

		- Pixel unpacking:
		  alternate unpack strategy using
		  unpacklo/unpackhi instructions.

	Result:
		SIMD PackedPair loading produced
		a significant improvement.
		Surprisingly promising in AVX512.

		64-bit transition-table loading did
		not improve performance.
		SIMD transition-table loading was
		consistently slower.
		Probably abandon.

		Alternate pixel unpacking was
		consistently slower.
		Probably abandon.

		The SIMD PackedPair load variant
		became the preferred baseline for
		future Exp210 experiments.

Exp210d:
	Bytewise-Permute experiment.

	Extend Exp210cx3 by using
	Bytewise-Permute to transform
	4-byte pixels into a denser layout
	suitable for MADD/HADD style
	Arithmetic.

	Expand throughput from 4 PackedPairs
	to 5 PackedPairs per Arithmetic stage.

	Result:
		Performance regressed relative to
		Exp210cx3.

		Bytewise-Permute itself does not
		appear to be the primary cost.

		Additional bookkeeping, register
		pressure, and/or the 5-PackedPair
		pipeline likely outweigh the
		expected throughput gains.

Exp210e:
	Simplified Bytewise-Permute
	experiment.

	Retain the Bytewise-Permute concept
	while reducing throughput back to
	4 PackedPairs.

	Uses a single-register permute path
	and avoids the additional complexity
	associated with the 5-PackedPair
	pipeline.

	Result:
		Significantly faster than Exp210d.

		Achieved parity with Exp0_Human3 and
		sometimes runs slightly faster.

		Demonstrates that Bytewise-Permute
		can be incorporated into a
		competitive AVX512 implementation
		when bookkeeping overhead is kept
		under control.

Exp210f:
	Bytewise-Permute Arithmetic
	validation experiment.

	Follow-up to Exp210e.

	Replace MADD-based Arithmetic with
	equivalent ADD-based Arithmetic while
	retaining the same Bytewise-Permute
	load/store pipeline.

	Motivation:
		Determine whether MADD provides
		a measurable advantage over a
		simple ADD-based implementation.

	Result:
		Performance remained effectively
		unchanged relative to Exp210e.

		Suggests MADD is not a significant
		contributor to performance for
		this workload.

		The Bytewise-Permute pipeline
		appears to be competitive with
		traditional unpack/pack-style
		Arithmetic.

Exp210g:
	Bytewise-Permute load-side
	validation experiment.

	Follow-up to Exp210f.

	Remove the load-side Bytewise-Permute
	while retaining the successful SIMD
	PackedPair load sequence.

	Adjust the store-side Bytewise-Permute
	to compensate for the different byte
	layout.

	Motivation:
		Determine whether load-side
		Bytewise-Permute provides a
		measurable benefit.

	Result:
		Answered the question:
		Unpack and Bytewise-Permute are comparable.

		Performance remained effectively
		unchanged relative to Exp210e and
		Exp210f.

		Suggests load-side Bytewise-Permute
		and unpack-style processing are
		broadly competitive.

Exp210h:
	Bytewise-Permute store-side
	validation experiment.

	Replace the store-side
	Bytewise-Permute with PackUS-style
	storage logic.

	Motivation:
		Determine whether Bytewise-Permute
		is significantly more expensive
		than PackUS for output packing.

	Result:
		Failed Validation, but answered the question:
		Packus and Bytewise-Permute are comparable.

		Produced incorrect output layout.

		Benchmarking was performed despite
		failed validation to estimate
		relative instruction cost.

		Performance remained comparable to
		the validated implementations.

		Suggests Bytewise-Permute is not
		significantly more expensive than
		PackUS for this workload.

Exp211a: hi-variance?
	AVX512 Vector Gather baseline.

	Replace Scalar Gather with Vector
	Gather while retaining the Exp210
	Arithmetic pipeline.

	Motivation:
		Establish a direct comparison
		between Scalar Gather and Vector
		Gather under otherwise equivalent
		conditions.

	Result:
		Significantly slower than the
		current Scalar Gather
		implementations.

		Serves as the baseline for future
		Vector Gather utilization
		experiments.

Exp211b/Exp210i: hi-variance
	AVX512 Vector Gather utilization
	experiment.

	Follow-up to Exp211a.

	Process all pixels obtained via
		Vector Gather across two Arithmetic
		stages, achieving 100% Gather
		utilization.

	Motivation:
		Determine whether increased Gather
		utilization can offset the overhead
		of AVX512 Vector Gather.

	Result:
		Substantially faster than Exp211a.

		Comparable to earlier high-
		utilization Vector Gather
		experiments.

		Exhibits the same high-variance
		behavior previously observed in
		the Exp206/Exp208 families.

		Produced some of the fastest
		individual benchmark runs observed
		thus far, warranting further
		investigation.

	Question:
		Does Vector Gather help once all
		other variables are controlled?
	ANSWER:
		Maybe, but the variance is so large
		that is spans from 1s better to 1s worse...
		if the median is lowered, then it could be
		a viable option.
		For 32-bit color, Vector Gather is not a clear win.

Exp211c:
	AVX512 Vector Gather refinement.

	Follow-up to Exp211a, Exp211b, and Exp204e.

	Gather only the PackedPairs required
	for a single Arithmetic stage and
	consume them immediately.

	Retain:
		- Vector Gather
		- Bytewise-Permute
		- ADD-based Arithmetic

	Motivation:
		Avoid multi-stage Gather
		bookkeeping and reduce the
		lifetime of gathered values,
		while maintaining 100% utilization
		of the Vector Gathered data.

	Result:
		~3.8 sec -- Shockingly good.

		Substantially faster than Exp211a
		and Exp211b.

		Consistently outperformed
		Exp210e, Exp210f, and
		Exp0_Human3 across all
		benchmark runs.

		Achieved the fastest benchmark
		runs observed thus far.

		The first AVX512 Vector Gather
		implementation to demonstrate a
		significant performance advantage
		over the Exp0_Human line.

		Suggests immediate consumption of
		gathered data is more beneficial
		than multi-stage Gather utilization
		for this workload.

		Exp211c demonstrates that:

			Immediate consumption
			+
			Interleaved Vector Gather
			+
			Bytewise-Permute

		outperforms higher-utilization
		SlidingWindow variants while also
		eliminating the historical AVX512
		high-variance behavior.

Exp211d:
	AVX512 Vector Gather
	SlidingWindow3StageVariant.

	Follow-up to Exp211c.

	Combine the stable interleaved
	Vector Gather pattern with the
	SlidingWindow approach previously
	explored in Exp206a.

	Retain:
		- Vector Gather
		- Bytewise-Permute
		- ADD-based Arithmetic

	Motivation:
		Achieve high Arithmetic
		utilization (93.75%) while
		avoiding the separate top/bottom
		Gather streams suspected of
		contributing to the historical
		high-variance behavior.

	Result:
		Substantially faster than Exp211b.

		Remained consistently slower than
		Exp211c despite 25% higher
		Arithmetic utilization.

		Did not reproduce the severe
		high-variance behavior previously
		observed in the Exp205/206/207/
		208/211b families.

		Suggests the overhead of
		SlidingWindow bookkeeping,
		additional register pressure,
		and longer value lifetimes
		outweigh the throughput gained
		from higher Arithmetic
		utilization.

		Provides supporting evidence that
		separate top/bottom AVX512 Vector
		Gather pattern may be a
		significant contributor to the
		historical high-variance issue.


Key Findings
------------

	- Wider reads are generally beneficial,
	  but not if register pressure causes
	  spilling or excessive bookkeeping.

	- Combining completed values into larger
	  outputs is not always beneficial.

		o Separate stores can outperform
		  wider stores when they reduce
		  register pressure.

		o The optimal write size may be
		  related to utilizing roughly one
		  SIMD register width for the
		  unpacked Arithmetic working set.
		  See Working Hypothesis.

	- Scalar register pressure can have a
	  measurable impact on SIMD performance.

		o Cached local-variables can outperform
		  repeated member-variable access.

		o Direct pointer iteration can
		  outperform index-based loop control
		  and address generation.

		o Variable lifetime can significantly
		  impact generated code quality.

		o Improving scalar code generation
		  can produce substantial performance
		  gains even when SIMD Arithmetic
		  remains unchanged.

	- SIMD register utilization is not the
	  only form of register pressure worth
	  monitoring.

	- Loop duplication can sometimes improve
	  throughput, provided it doesn't increase
	  register pressure excessively.

	- Aligned transition-table data produced
	measurable improvements across the entire
	benchmark suite.

	- The historical AVX512
	  high-variance issue appears
	  strongly correlated with using
	  separate AVX512 Vector Gather
	  streams for top and bottom
	  PackedPairs.

		o Stable implementations either
		  use Scalar Gather or a single
		  interleaved AVX512 Vector
		  Gather.

		o This is currently the strongest
		  observed correlation regarding
		  the AVX512 high-variance issue.


Working Hypothesis
------------------
	Winning implementations tend to
	expand data until the unpacked
	working set comfortably occupies
	approximately one SIMD register.

	Expanding substantially beyond this
	point may increase bookkeeping
	overhead faster than useful work.

	Observed across BitCanvas8,
	BitCanvas16, and BitCanvas32, but
	not yet rigorously established.


Current Assessment
------------------

 MMX_Assembly:
	- Best pure-MMX implementation.

Exp0_Human3:
	- Best SSE2 implementation.

Exp211c:
	- Best AVX512 implementation.
	- Current overall SIMD leader!


Future Investigation
--------------------

	- Sliding-window Gather strategy.

		Reuse excess PackedPairs from
		previous iterations to reduce
		Gather waste and increase Gather
		utilization from 62.5% toward
		93.75%.

	- Alternative reduction strategies
	  (ADD, HADD, MADD).

	- Decay implementation using
	  _mm512_mulhi_epu16().

Open / Driving Questions:
-------------------------
- Compare Exp0_Human and Exp203d assembly
  to determine why the simpler algorithm
  remains significantly faster.
	o Caching frequently-used member variables in local variables produced a substantial improvement in the Exp203 lineage.
	o Replacing the combined 64-bit output path with independent 32-bit stores further reduced overhead.
- revisit all the winners for each tier (across all BitCanvas) and see if this "cache in locals" makes a difference there too.
	o Parameterize the member access in Gather stages.
- review all the winners at each tier (across all BitCanvas) to determine if it's maxed out using the full register width during the main Arithmetic operations, or if it's using MORE. (I suppose "more" could theoretically have better thoughput AS LONG AS doing so doesn't spill... but I'm curious about how this hypothesis/principle compares to what we measured as the best.... and if we're not already following that principle, does changing that provide any improvements in the other BitCanvas implementations?).
	o BitCanvas8 is oversaturated (w.r.t. the max out SIMD width principle). It's worth revisiting to see if the UNPACKED width matching the SIMD width results in higher throughput, even if it involves smaller stores.
	o BitCanvas16...

Arithmetic Strategy by Bit Depth (brainstorming)
------------------------------------------------

BitCanvas8:
 - widen from 8bit to 16bit to provide enough room for calculations, as 8bit lanes are too narrow.

BitCanvas16:
 - mask and process pixels for each color channel in parallel; colors are processed in series. No widening necessary, as 16bit lanes are plenty.

BitCanvas32:
 - widen and process all 3 color channels simultaneously.

It's kinda funny that 32bit pixels are "too big" and 8-bit pixels are "too small"
and 16bit pixels are "just right" to balance the transition-table reads with
the pixel reads to maintain SIMD register saturation through the pipeline
given the constraints of AVX Gather.

BitCanvas24:
 - 24-bit pixels are naturally hostile to SIMD, because 3-bytes doesn't divide evenly
   except for AVX512 (64bytes), **EXCEPT** that those 3 bytes unpacked to 6 bytes
   for working set means it again doesn't divide evenly at the width that is necessary to perform Arithmetic.
 - The best BitCanvas24 strategy may not resemble BitCanvas8, 16, or 32.
 - Even using a mask strategy leaves the data a little wider than necessary,
   so extra processing may be necessary regardless of strategy/approach.
 - Need to think about how to efficiently pack/unpack/transform 3 byte pixels
   to/from 2 byte lanes for processing.

Arithmetic Strategy by Bit Depth
--------------------------------

	BitCanvas8:
		Widen from 8-bit to 16-bit to provide
		sufficient room for Arithmetic.

	BitCanvas16:
		Mask and process color channels in
		parallel. Colors are processed in
		series. No widening required; 16-bit
		lanes already provide ideal room.

	BitCanvas32:
		Widen and process all color channels
		simultaneously.

				o Similar in spirit to
				  BitCanvas8, but the data
				  layout prevents HADD-based
				  reductions.

				o Unlike BitCanvas16, color
				  channels do not need to be
				  masked, separated, and
				  recombined.

	Observation:
		Each BitCanvas bit depth favors a
		different Arithmetic strategy due to
		data layout.

		The optimal SIMD strategy appears to be
		heavily influenced by how naturally the
		pixel layout maps onto SIMD lane
		structure.

		BitCanvas8:
				Widen and accumulate.

		BitCanvas16:
				Separate color channels and
				process colors in series.

		BitCanvas32:
				Widen and process all color
				channels simultaneously.

		This suggests a hypothetical
		BitCanvas24 may require yet another
		strategy rather than being a simple
		variation of BitCanvas8, 16, or 32.

BitCanvas24 (Future Investigation):
		24-bit pixels reduce memory bandwidth
		requirements by 25% relative to
		BitCanvas32.

		However, 24-bit pixels are naturally
		hostile to SIMD. 24-bit data does not
		align naturally to SIMD register widths
		below 512-bits, and widening breaks
		that possible layout.

		BitCanvas24 may require a very different
		Arithmetic strategy rather than a variant
		of BitCanvas8, BitCanvas16, or BitCanvas32.

		Need to think about how to efficiently
		pack/unpack/transform 3 byte pixels
		to/from 2 byte lanes for processing.

	Brainstorming 24-bit Strategies:
		o BitCanvas8 variant: Bytewise permute? I think this is DOA. I can't bytewise permute to 3 different SIMD registers. (Or could I mean 3 "ranges" within 1 register? NO! That's equivalent to NovelVariant2)
		o BitCanvas16 variant: masking/shifting? The problem is that I would need to shift bits at different points by different values, so I think this is likely DOA.
		o BitCanvas32 variant: leave 1 byte unused (just like BitCanvas32). That way we could use the natural pack/unpack operations... 128bits. 16 bytes, 8 bytes which means using 6 of the 8 bytes.... the same as BitCanvas32
		o RGB Planes: RRRR GGGG BBBB (AHA! AI had an idea that was equivalent to my original BitCanvas8 variant)
		o Novel variant? Bytewise Permute, but leave the color channels interleaved
		(though given permute, we COULD reorder AT ZERO ADDITIONAL COST so that HADD is an option),
		then in either case, using 60 of the 64 bytes of AVX512 registers
		we can process 10 whole source pixels per vector
		which means 5 output pixels throughput per iteration,
		when original BitCanvas32 will have 8 source pixels, 4 output pixels.
		This sounds best so far (less reading, more throughput),
		of course I'll have to run the experiment to find out...
		but I think we almost have to use permute to transform from
		3-byte "conceptual lanes" to 2-byte "real lanes" for Arithmetic,
		anything else will involve repeated masking/shifting,
		which means whatever shuffling we do for the "BitCanvas32 variant strategy"
		will necessarily have lower throughput, since it would process
		1 fewer output pixel in the same number of SIMD instructions.
		Even if I'm wrong, this is just brainstorming for ideas long in the future.

BitCanvas24 Observation:

		RGB24 may not realize the expected
		memory-bandwidth advantage because
		Gather operations naturally read
		32-bit elements.

		This shifts the focus from storage
		efficiency toward Arithmetic density
		and SIMD lane utilization.

		Many proposed BitCanvas24 Arithmetic
		strategies may therefore be directly
		applicable to BitCanvas32 AVX512
		experiments.

		If Gather fundamentally operates on
		32-bit elements, BitCanvas24 may not
		realize the expected 25% memory-
		bandwidth reduction.

		This reduces the value of creating a
		separate BitCanvas24 implementation,
		since many candidate Arithmetic
		strategies can be investigated directly
		within BitCanvas32 using the existing
		32-bit storage format.

		Therefore the BitCanvas24 Future
		Investigation has been demoted to
		a series of Arithmetic experiments
		in BitCanvas32.

BitCanvas24 / BitCanvas32 Arithmetic Strategy Ideas
===================================================

Status Legend:
	Viable      = Worth experimenting with.
	Weak        = Plausible, but unlikely contender.
	Historic    = Investigated previously; unlikely.
	Obsolete    = Superseded by newer understanding.

1. BitCanvas8 Variant / RGB Planes (Weak)
2. BitCanvas16 Variant (Weak)
3. BitCanvas32 Variant (Viable)
4. Permanent RGB Planes (Historic)
5. SIMD-Width-Native Working Set
   o Novel Variant 1 (Viable)
   o Novel Variant 2 (Viable)
6. Dedicated BitCanvas24 (Obsolete)

1. BitCanvas8-inspired Variant -- RGB Planes
   Status: Weak

		Reorder RGB data into temporary
		RGB planes (separate vectors) and
		process similarly to BitCanvas8.

			RRRRRRRR...
			GGGGGGGG...
			BBBBBBBB...

		Advantages:
				Very clean Arithmetic.
				HADD-friendly.

		Concerns:
				High Gather cost.
				High register pressure.
				Requires substantial data
				rearrangement before Arithmetic.
				Reduced Arithmetic density.
				Much larger working set.


2. BitCanvas16-inspired Variant
   Status: Weak

		Gather RGB data, then use masking
		and shifting to isolate color
		channels for Arithmetic.

		Concern:
				Repeated mask/shift operations
				likely make this inferior to a
				permute-based approach.


3. BitCanvas32-inspired Variant
   Status: Viable (but identical to the current BitCanvas32 Arithmetic stage)

		Load RGB as XRGB.

		Ignore Alpha lanes during Arithmetic.

		Essentially the current BitCanvas32
		strategy.


4. Permanent RGB Planes
   Status: Historic

		Internal buffer stored as:

				RRRR...
				GGGG...
				BBBB...

		instead of interleaved RGB.

		Previous investigations suggested costs
		lost to locality outweighed benefits.


5. SIMD-Width-Native Working Set
   Status: Viable (Leading Idea)

		Choose Gather size so that the
		unpacked Arithmetic working set
		nearly fills a SIMD register.

		Use bytewise permute operations to
		transform gathered RGB data into an
		Arithmetic-friendly layout whose
		widened form nearly fills the SIMD
		register width.

		Sub-strategies:

				A. Interleaved: RGBRGB...
					Uses more of the SIMD width.

				B. Grouped: RRGGBB...
					Enables HADD-style reductions.

		Example AVX512 concept:

				10 RGB pixels
				= 30 useful bytes

				Widen

				= 60 working bytes

				leaving only 4 unused bytes
				in a 64-byte AVX512 register.

		Expected advantages:
				Higher Arithmetic density.
				Higher output pixel throughput.


6. Dedicated BitCanvas24
   Status: Obsolete

		Original motivation:

				25% smaller pixels
				25% less storage
				-> less memory traffic

		Current concern:

				AVX Gather operations naturally
				require reading 32-bit elements.

		Therefore RGB24 may provide little
		or no Gather advantage over RGB32.

		Most interesting Arithmetic ideas
		can be explored directly within
		BitCanvas32 without creating a
		separate BitCanvas24 implementation.

		Therefore BitCanvas24 is Obsolete unless
		we find a novel Algorithm or data format
		that aligns with AVX Gather or otherwise
		has substantial benefits that offset the
		expected required costs.

 ****************************************************************************/
#ifndef ASM_DECAY
#define ASM_DECAY(d) 0x##d##d##d##d
#endif
#ifndef DECAY_SHIFT
#define DECAY_SHIFT 6  //2^6 - 1 == 003F
// WARNING: Leave this a macro!!! Never blindly accept "replace macro with constexpr" suggestions for anything referenced inside __asm.
// BAD: inline constexpr dword_t  DECAY_SHIFT = 6; //2^6 - 1 == 003F
// BAD! Made the MMX assembly routine look like TV Static!
#endif


#ifdef USE_MMX_INTRINSICS
/****************************************************************************
 *
 * @brief Optimized using MMX intrinsics
 *
 * EXPERIMENTAL, NOT USED by default. Only the MMX or CPP implementations
 * are used in 32bit color, depending on the CPU capabilities.
 *
 * I *think* this was slower than the MMX assembly version, but that measurement
 * was decades ago; what I know for sure is this implementation was to explore
 * and learn to use intrinsics, and compare performance between.
 *
 * pre: delta fields are precalculated
 *
 ****************************************************************************/
void BitCanvas32::DoDelta_MMX_Intrinsics(const PIXELMAP* lpTransitionTable)
{
	const __m64    m_zero = _mm_setzero_si64();
	const __m64    decay_factor = _mm_set1_pi16(0x3F);
	__m64    pixels_12;
	__m64    pixels_34;
	__m64    upper_pixel_sum;
	__m64    lower_pixel_sum;
	__m64    px1;
	__m64    px2;
	__m64    px3;
	__m64    px4;
	__m64    final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	//    const dword_t    bufferWidth = m_nBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t  pixelOffset = 0;
	dword_t  pixel;
	dword_t  pixel3;
#pragma message( "hehe" )

	do
	{
		pixel = lpTransitionTable[pixelOffset];
		pixel3 = pixel + m_dwBufferWidth;

		pixels_12 = *((__m64*) & (readBase[pixel]));    /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = *((__m64*) & (readBase[pixel3]));   /* read in pixels 3 & 4 using a single memory read operation */

		px1 = _m_punpckhbw(pixels_12, m_zero);  /* unpack pixel 1 */
		px2 = _m_punpcklbw(pixels_12, m_zero);  /* unpack pixel 2 */
		upper_pixel_sum = _m_paddw(px1, px2);   /* sum the top 2 pixels */


		px3 = _m_punpckhbw(pixels_34, m_zero);  /* unpack pixel 3 */
		px4 = _m_punpcklbw(pixels_34, m_zero);  /* unpack pixel 4 */
		lower_pixel_sum = _m_paddw(px3, px4);   /* sum the bottom two pixels */


		final_pixel = _m_paddw(upper_pixel_sum, lower_pixel_sum);    /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		final_pixel = _m_pmullw(final_pixel, decay_factor);
		final_pixel = _m_psrlwi(final_pixel, DECAY_SHIFT + 2);

		final_pixel = _m_packuswb(final_pixel, m_zero);    /* pack the average back into pixel format */


		writeBase[pixelOffset] = _m_to_int(final_pixel);

		pixelOffset++;
	} while (pixelOffset < bufferLength);

	_m_empty();  /* clear the MMX state */
}
#endif


#define buffer_length     eax
#define source_offset     ebx
#define pixel_offset      ecx
#define buffer_width      edx
#define write_base        edi
#define read_base         esi
#define trans_base        esp

#define mmx_zero          mm0
#define mmx_p1            mm1
#define mmx_p2            mm2
#define mmx_p3            mm3
#define mmx_p4            mm4
#define mmx_decay         mm7

#ifdef USE_MMX_ASSEMBLY
/****************************************************************************
 *
 * @brief Optimized using MMX assembly.
 *
 * This is the version used if the processor supports MMX instructions
 *
 ****************************************************************************/
void BitCanvas32::DoDelta_MMX_Assembly(const PIXELMAP* lpTransitionTable)
{
	const   dword_t    widthPixels = m_dwBufferWidth;
	const   dword_t    bufferLength = widthPixels * m_dwBufferHeight;
	dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	dword_t    espBackup;

	__asm
	{
		mov       espBackup, esp;  /* backup esp */

		mov       eax, 0x003f003f;            /* load the decay factor */
		//        movd      mm1, eax;
		//        movq      mmx_decay, mm1;
		//        punpcklwd mmx_decay, mm1;

		movd      mmx_decay, eax;
		movq      mm1, mmx_decay;
		psllq     mm1, 16;
		por       mmx_decay, mm1;

		pxor      mmx_zero, mmx_zero;

		mov       buffer_length, bufferLength;
		xor pixel_offset, pixel_offset;
		mov       read_base, readBase;
		mov       write_base, writeBase;
		mov       buffer_width, widthPixels;
		mov       trans_base, lpTransitionTable;


	next_pixel:
		mov       source_offset, dword ptr[trans_base + pixel_offset * 4];  /* get the transition pixel offset */

		lea       source_offset, [read_base + source_offset * 4];  /* get the address of pixel 1 */

		movq      mmx_p1, qword ptr[source_offset];    /* get the top two pixels */
		inc       pixel_offset;                                     /* increment pixel offset */
		movq      mmx_p3, qword ptr[source_offset + buffer_width * 4];    /* get lover two pixels */



		movq      mmx_p2, mmx_p1;        /* copy double pixel12 */
		movq      mmx_p4, mmx_p3;        /* copy double pixel34 */

		punpcklbw mmx_p1, mmx_zero;    /* unpack pixel 1 */
		punpckhbw mmx_p2, mmx_zero;    /* unpack pixel 2 */
		paddw     mmx_p1, mmx_p2;      /* sum top two pixels */

		punpcklbw mmx_p3, mmx_zero;    /* unpack pixel 3 */
		punpckhbw mmx_p4, mmx_zero;    /* unpack pixel 4 */
		paddw     mmx_p3, mmx_p4;      /* sum bottom two pixels */

		paddw     mmx_p1, mmx_p3;    //sum top and bottom rows */



		/* decay the buffer (ie: make it slightly darker than the average) */
		pmullw    mmx_p1, mmx_decay;
		psrlw     mmx_p1, DECAY_SHIFT + 2;

		packuswb  mmx_p1, mmx_zero; /* pack the average back into pixel format */



		movd      dword ptr[write_base + pixel_offset * 4 - 4], mmx_p1; /* write average pixel */

		cmp       buffer_length, pixel_offset;
		jne       next_pixel;         /* while bufferLength != pixelOffset */

		mov       esp, espBackup;  /* restore esp */
		emms;                      /* clear the mmx state */

		/* CopyLastLine */
		//mov       esi, write_base;
		//lea       edi, [write_base + buffer_length * 4];
		//lea       ecx, [buffer_width + 1];
		//rep       movsd; /* copy ecx dwords from [esi] to [edi]*/
	}
}
#endif


// Intrinsics Experiment (AI)
// AI implementation, Human found and FIXED the problem!
void BitCanvas32::DoDelta_SSE2_experiment0ai_FIXED(const PIXELMAP* lpTransitionTable)
{
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = widthPixels * m_dwBufferHeight;
	const __m128i zero = _mm_setzero_si128(); // 128-bit zero value
	const __m128i decay = _mm_set1_epi16(0x003f);

	for (dword_t pixelOffset = 0;
		pixelOffset < bufferLength;
		++pixelOffset)
	{
		dword_t pixel = lpTransitionTable[pixelOffset];

		dword_t* src = &m_pReadBuffer32[pixel];

		//
		// p1 p2
		//
		const __m128i top = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(src)); // loads 8 bytes from memory into the low 64 bits of an __m128i value and sets the upper 64 bits to zero.

		//
		// p3 p4
		//
		const __m128i bottom = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(src + widthPixels)); // loads 8 bytes from memory into the low 64 bits of an __m128i value and sets the upper 64 bits to zero.

		//
		// unpack to 16-bit channels
		//
		__m128i topLo = _mm_unpacklo_epi8(top, zero); // interleaves the lower 8 bytes of two 128 - bit vectors, alternating bytes from a and b. (a0, b0, a1, b1, a2, b2, a3, b3)
		__m128i topHi = _mm_unpackhi_epi8(top, zero); // interleaves the upper 8 bytes of two 128-bit vectors, alternating bytes from a and b. [a8, b8, a9, b9, …, a15, b15]
		__m128i bottomLo = _mm_unpacklo_epi8(bottom, zero);
		__m128i bottomHi = _mm_unpackhi_epi8(bottom, zero);

		//
		// sum p1+p2
		//
		__m128i sum = _mm_add_epi16(topLo, topHi);

		//
		// sum p3+p4
		//
		sum = _mm_add_epi16(sum, _mm_add_epi16(bottomLo, bottomHi));

		//
		// apply decay
		//
		sum = _mm_mullo_epi16(sum, decay); // multiplies the eight corresponding 16-bit lanes in two 128-bit integer vectors and keeps the low 16 bits of each product.
		sum = _mm_srli_epi16(sum, DECAY_SHIFT + 2); // shifts each of the eight 16-bit lanes in a right by count bits, filling the vacated high bits with zeros. Bits shifted off the right are discarded.

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// NOTE: this works, but I think would be more accurate to sum BEFORE the decay
		// That said, if this is significantly faster, it may be worth considering loosing a bit of precision for speed.
		// But the main point is that we HAD the data in the original implementatioon, but we discarded the upper 32bits of the lower 64bits.
		__m128i    high_bits_sum = _mm_srli_si128(sum, 8); // shift right 8 bytes
		__m128i    low_bits_sum = _mm_move_epi64(sum); // take the low 64 bits

		sum = _mm_add_epi16(high_bits_sum, low_bits_sum);    /* sum the 2 sums */

		//
		// repack
		//
		__m128i packed = _mm_packus_epi16(sum, zero); // converts the 16 signed 16-bit lanes in a and b into 16 unsigned 8-bit values, saturating each value to the range 0–255.
													// The result’s low 8 bytes come from a; its high 8 bytes come from b.For example, a negative input becomes 0, and a value above 255 becomes 255.


		//
		// store one result pixel
		//
		m_pWriteBuffer32[pixelOffset] = _mm_cvtsi128_si32(packed); // extracts the lowest 32 bits of an __m128i value and returns them as a signed 32-bit integer (int). The other 96 bits are ignored.
	}
}


// Human implementation, Human found and FIXED the problems!
// PackedPair
void BitCanvas32::DoDelta_SSE2_experiment0human_Intrinsics_FIXED(const PIXELMAP* lpTransitionTable)
{
	const __m128i    m_zero = _mm_setzero_si128();
	const __m128i    decay_factor = _mm_set1_epi16(0x3F);
	__m128i    pixels_12;
	__m128i    pixels_34;
	__m128i    pixel_sum_13_24;
	__m128i    px12;
	__m128i    px34;
	__m128i    high_bits_sum_13;
	__m128i    low_bits_sum_24;
	__m128i    final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	//const dword_t    bufferWidth = m_nBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t  pixelOffset = 0;
	dword_t  pixel;
	dword_t  pixel3;

	do
	{
		pixel = lpTransitionTable[pixelOffset];
		pixel3 = pixel + m_dwBufferWidth;

		pixels_12 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel])));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel3]))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm_srli_si128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits

		final_pixel = _mm_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		final_pixel = _mm_mullo_epi16(final_pixel, decay_factor);   // multiply by decay_factor
		final_pixel = _mm_srli_epi16(final_pixel, DECAY_SHIFT + 2); // shift right (DECAY_SHIFT + 2) bits

		final_pixel = _mm_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */


		writeBase[pixelOffset] = _mm_cvtsi128_si32(final_pixel); // take the low 32bits

		pixelOffset++;
	} while (pixelOffset < bufferLength);
}

// Exp0_Human2: Scratch space to apply the learnings from the Exp203 line to the Exp0Human line.
void BitCanvas32::DoDelta_SSE2_experiment0human2(const PIXELMAP* lpTransitionTable)
{
	const __m128i m_zero = _mm_setzero_si128();
	const __m128i decay_factor = _mm_set1_epi16(63);
	__m128i    pixels_12;
	__m128i    pixels_34;
	__m128i    pixel_sum_13_24;
	__m128i    px12;
	__m128i    px34;
	__m128i    high_bits_sum_13;
	__m128i    low_bits_sum_24;
	__m128i    final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	do
	{
		const dword_t pixel = *pTransition++;
		const dword_t pixel3 = pixel + widthPixels;

		pixels_12 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel])));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel3]))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm_srli_si128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits

		final_pixel = _mm_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		final_pixel = _mm_mullo_epi16(final_pixel, decay_factor);   // multiply by decay_factor
		final_pixel = _mm_srli_epi16(final_pixel, DECAY_SHIFT + 2); // shift right (DECAY_SHIFT + 2) bits

		final_pixel = _mm_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm_cvtsi128_si32(final_pixel); // take the low 32bits

		const dword_t  pixelB1 = *pTransition++;
		const dword_t  pixelB3 = pixelB1 + widthPixels;

		pixels_12 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB1])));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3]))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm_srli_si128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits

		final_pixel = _mm_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		final_pixel = _mm_mullo_epi16(final_pixel, decay_factor);   // multiply by decay_factor
		final_pixel = _mm_srli_epi16(final_pixel, DECAY_SHIFT + 2); // shift right (DECAY_SHIFT + 2) bits

		final_pixel = _mm_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm_cvtsi128_si32(final_pixel); // take the low 32bits
	} while (pWrite < pWriteEnd);
}

// Exp0_Human3: Remove unnecessary _mm_move_epi64; add _mm_mulhi_epu16
void BitCanvas32::DoDelta_SSE2_experiment0human3(const PIXELMAP* lpTransitionTable)
{
	const __m128i m_zero = _mm_setzero_si128();
	__m128i    pixels_12;
	__m128i    pixels_34;
	__m128i    pixel_sum_13_24;
	__m128i    px12;
	__m128i    px34;
	__m128i    high_bits_sum_13;
	__m128i    low_bits_sum_24;
	__m128i    final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	do
	{
		const dword_t pixel = *pTransition++;
		const dword_t pixel3 = pixel + widthPixels;

		pixels_12 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel])));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel3]))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm_srli_si128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		const __m128i decay_scale = _mm_set1_epi16(16128); // 16128 = 63 * 256
		final_pixel = _mm_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm_cvtsi128_si32(final_pixel); // take the low 32bits

		const dword_t  pixelB1 = *pTransition++;
		const dword_t  pixelB3 = pixelB1 + widthPixels;

		pixels_12 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB1])));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3]))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm_srli_si128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		final_pixel = _mm_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm_cvtsi128_si32(final_pixel); // take the low 32bits
	} while (pWrite < pWriteEnd);
}

// Construct a 4-pixel SIMD source vector using scalar
// gathers and PINSRW.
//
// Used by the Traditional Arithmetic experiments.
__forceinline __m128i BitCanvas32::Exp200_SSE2_TraditionalGather128(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, const dword_t xOffset, const dword_t yOffset)
{
	const dword_t rowOffset = yOffset ? m_dwBufferWidth : 0;

	return _mm_set_epi32(
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 3] + rowOffset + xOffset],
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 2] + rowOffset + xOffset],
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 1] + rowOffset + xOffset],
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 0] + rowOffset + xOffset]);
}

// Gather 4 packed 32-bit source values.
//
// Each word contains two adjacent source pixels,
// allowing the Packed-Domain arithmetic path to
// process both pixels simultaneously.
__forceinline __m128i BitCanvas32::Exp201a_SSE2_PackedPairGather128(const PIXELMAP* lpTransitionTable, dword_t pixelOffset, dword_t rowOffset)
{
	// PairA = pixels12 or pixels34
	const dword_t pA13 = lpTransitionTable[pixelOffset + 0] + rowOffset;
	const dword_t pA24 = lpTransitionTable[pixelOffset + 0] + rowOffset + 1;
	// PairB = pixels12 or pixels34
	const dword_t pB13 = lpTransitionTable[pixelOffset + 1] + rowOffset;
	const dword_t pB24 = lpTransitionTable[pixelOffset + 1] + rowOffset + 1;

	return _mm_set_epi32(
		*reinterpret_cast<const dword_t*>(&m_pReadBuffer32[pB24]),
		*reinterpret_cast<const dword_t*>(&m_pReadBuffer32[pB13]),
		*reinterpret_cast<const dword_t*>(&m_pReadBuffer32[pA24]),
		*reinterpret_cast<const dword_t*>(&m_pReadBuffer32[pA13]));
}

__forceinline __m128i BitCanvas32::Exp201b_SSE2_PackedPairGather128(const PIXELMAP* lpTransitionTable, dword_t pixelOffset, dword_t rowOffset)
{
	// PairA = pixels12 or pixels34
	const dword_t pA12_34 = lpTransitionTable[pixelOffset + 0] + rowOffset;
	// PairB = pixels12 or pixels34
	const dword_t pB12_34 = lpTransitionTable[pixelOffset + 1] + rowOffset;

	uint64_t pairA = *reinterpret_cast<uint64_t*>(&m_pReadBuffer32[pA12_34]);
	uint64_t pairB = *reinterpret_cast<uint64_t*>(&m_pReadBuffer32[pB12_34]);

	return _mm_set_epi64x(pairB, pairA);
}

__forceinline __m128i Exp200_SSE2_TraditionalMathKernel_BASELINE(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	const __m128i zero = _mm_setzero_si128(); // 128-bit zero value
	const __m128i decay63 = _mm_set1_epi16(0x003f);

	__m128i px1 = _mm_unpacklo_epi8(p1, zero); /* unpack pixel 1 for destination A abd B */
	__m128i px2 = _mm_unpacklo_epi8(p2, zero); /* unpack pixel 2 for destination A abd B */
	__m128i sum = _mm_add_epi16(px1, px2); /* sum pixel rows 1 and 2 */

	__m128i px3 = _mm_unpacklo_epi8(p3, zero); /* unpack pixel 3 for destination A abd B */
	sum = _mm_add_epi16(sum, px3);
	__m128i px4 = _mm_unpacklo_epi8(p4, zero); /* unpack pixel 4 for destination A abd B */
	sum = _mm_add_epi16(sum, px4);

	__m128i final_pixelAB = _mm_mullo_epi16(sum, decay63);   // multiply by decay_factor
	final_pixelAB = _mm_srli_epi16(final_pixelAB, DECAY_SHIFT + 2); // shift right (DECAY_SHIFT + 2) bits

	final_pixelAB = _mm_packus_epi16(final_pixelAB, zero); /* pack the average back into 32bit pixel format */


	////////////////////////////////////

	px1 = _mm_unpackhi_epi8(p1, zero); /* unpack pixel 1 for destination A abd B */
	px2 = _mm_unpackhi_epi8(p2, zero); /* unpack pixel 2 for destination A abd B */
	sum = _mm_add_epi16(px1, px2); /* sum pixel rows 1 and 2 */

	px3 = _mm_unpackhi_epi8(p3, zero); /* unpack pixel 3 for destination A abd B */
	sum = _mm_add_epi16(sum, px3);
	px4 = _mm_unpackhi_epi8(p4, zero); /* unpack pixel 4 for destination A abd B */
	sum = _mm_add_epi16(sum, px4);

	__m128i final_pixelCD = _mm_mullo_epi16(sum, decay63);   // multiply by decay_factor
	final_pixelCD = _mm_srli_epi16(final_pixelCD, DECAY_SHIFT + 2); // shift right (DECAY_SHIFT + 2) bits

	final_pixelCD = _mm_packus_epi16(final_pixelCD, zero); /* pack the average back into 32bit pixel format */

	//final_pixelCD = _mm_slli_si128(final_pixelCD, 8); // move the low bits to high bits (shift left 8 bytes)
	final_pixelAB = _mm_slli_si128(final_pixelAB, 8); // move the low bits to high bits (shift left 8 bytes)

	return _mm_or_si128(final_pixelAB, final_pixelCD);
}

__forceinline __m128i Exp201a_SSE2_PackedPairMathKernel(__m128i top, __m128i bottom)
{
	const __m128i zero = _mm_setzero_si128(); // 128-bit zero value
	const __m128i decay63 = _mm_set1_epi16(0x003f);

	__m128i pixels_12 = top;
	__m128i pixels_34 = bottom;

	__m128i px12 = _mm_unpacklo_epi8(pixels_12, zero); /* unpack pixels 12 */
	__m128i px34 = _mm_unpacklo_epi8(pixels_34, zero); /* unpack pixels 34 */
	__m128i pixel_sum_13_24 = _mm_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

	// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
	// More accurate to sum BEFORE decay step
	__m128i high_bits_sum_13 = _mm_srli_si128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
	__m128i low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits

	__m128i final_pixelA = _mm_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

	/* decay the buffer (ie: make it slightly darker than the average) */
	// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
	// Since we already added 4 pixels, we *also* need to divide by 4 as well.
	// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
	final_pixelA = _mm_mullo_epi16(final_pixelA, decay63);   // multiply by decay_factor
	final_pixelA = _mm_srli_epi16(final_pixelA, DECAY_SHIFT + 2); // shift right (DECAY_SHIFT + 2) bits

	final_pixelA = _mm_packus_epi16(final_pixelA, zero); /* pack the average back into 32bit pixel format */

	///////////////////////////////////////////////////////////////

	px12 = _mm_unpackhi_epi8(pixels_12, zero); /* unpack pixels 12 */
	px34 = _mm_unpackhi_epi8(pixels_34, zero); /* unpack pixels 34 */
	pixel_sum_13_24 = _mm_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

	// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
	// More accurate to sum BEFORE decay step
	high_bits_sum_13 = _mm_srli_si128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
	low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits

	__m128i final_pixelB = _mm_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

	/* decay the buffer (ie: make it slightly darker than the average) */
	// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
	// Since we already added 4 pixels, we *also* need to divide by 4 as well.
	// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
	final_pixelB = _mm_mullo_epi16(final_pixelB, decay63);   // multiply by decay_factor
	final_pixelB = _mm_srli_epi16(final_pixelB, DECAY_SHIFT + 2); // shift right (DECAY_SHIFT + 2) bits

	final_pixelB = _mm_packus_epi16(final_pixelB, zero); /* pack the average back into 32bit pixel format */

	final_pixelB = _mm_slli_si128(final_pixelB, 4); // move the low bits to high bits (shift left 8 bytes)

	return _mm_or_si128(final_pixelA, final_pixelB);
}

// Straightforward implementation just to work out any issues writing the algorithm in SSE2.
// Requires widening to 32bit lanes to prevent overflowing the 16bit lanes.
// We really have 17bits of information we're working with, so it's a shame it doesn't fit neatly within 16bits,
// but that's why we're starting with a straightforward implementation, to work out issues like this!
void BitCanvas32::DoDelta_SSE2_experiment200a_BASELINE(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 4 DWORD pixels
	//
	while (destPixelOffset + 3 < m_dwBufferLength)
	{
		const __m128i p1 = Exp200_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp200_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		const __m128i p3 = Exp200_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		const __m128i p4 = Exp200_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		const __m128i result = Exp200_SSE2_TraditionalMathKernel_BASELINE(p1, p2, p3, p4);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 4;
	}

	//
	// Existing scalar tail loop.
	//
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::Exp200_ScalarTail(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset)
{
	dword_t    p1, p2, p3, p4;
	dword_t    pixel, pixel3;

	while (destPixelOffset < m_dwBufferLength)
	{
		pixel = lpTransitionTable[destPixelOffset];
		pixel3 = pixel + m_dwBufferWidth;
		p1 = m_pReadBuffer32[pixel];
		p2 = m_pReadBuffer32[pixel + 1];
		p3 = m_pReadBuffer32[pixel3];
		p4 = m_pReadBuffer32[pixel3 + 1];

		m_pWriteBuffer32[destPixelOffset] =
			RGB32(
				((RFromRGB32(p1) + RFromRGB32(p2) + RFromRGB32(p3) + RFromRGB32(p4)) * 63 >> 8),
				((GFromRGB32(p1) + GFromRGB32(p2) + GFromRGB32(p3) + GFromRGB32(p4)) * 63 >> 8),
				((BFromRGB32(p1) + BFromRGB32(p2) + BFromRGB32(p3) + BFromRGB32(p4)) * 63 >> 8)
			);
		++destPixelOffset;
	}
}

void BitCanvas32::DoDelta_SSE2_experiment201a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 2 DWORD pixels
	//
	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const __m128i top = Exp201a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp201a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp201a_SSE2_PackedPairMathKernel(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 2;
	}

	//
	// Existing scalar tail loop.
	//
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment201b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 2 DWORD pixels
	//
	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const __m128i top = Exp201b_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp201b_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp201a_SSE2_PackedPairMathKernel(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 2;
	}

	//
	// Existing scalar tail loop.
	//
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

__m128i Exp202a_SSE2_TraditionalMathKernel(__m128i p1, __m128i p2, __m128i p3, __m128i p4)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	//
	// Pixels A+B
	//
	__m128i p1Lo = _mm_unpacklo_epi8(p1, zero);
	__m128i p2Lo = _mm_unpacklo_epi8(p2, zero);
	__m128i p3Lo = _mm_unpacklo_epi8(p3, zero);
	__m128i p4Lo = _mm_unpacklo_epi8(p4, zero);
	__m128i sumLo = _mm_add_epi16(_mm_add_epi16(p1Lo, p2Lo), _mm_add_epi16(p3Lo, p4Lo));

	//
	// Pixels C+D
	//
	__m128i p1Hi = _mm_unpackhi_epi8(p1, zero);
	__m128i p2Hi = _mm_unpackhi_epi8(p2, zero);
	__m128i p3Hi = _mm_unpackhi_epi8(p3, zero);
	__m128i p4Hi = _mm_unpackhi_epi8(p4, zero);
	__m128i sumHi = _mm_add_epi16(_mm_add_epi16(p1Hi, p2Hi), _mm_add_epi16(p3Hi, p4Hi));

	//
	// Apply decay.
	//
	sumLo = _mm_mullo_epi16(sumLo, decay63);
	sumHi = _mm_mullo_epi16(sumHi, decay63);
	sumLo = _mm_srli_epi16(sumLo, DECAY_SHIFT + 2);
	sumHi = _mm_srli_epi16(sumHi, DECAY_SHIFT + 2);

	//
	// Restore packed pixels.
	//
	return _mm_packus_epi16(sumLo, sumHi);
}

__forceinline __m128i BitCanvas32::Exp202a_SSE2_TraditionalGather128(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t xOffset, dword_t yOffset)
{
	const dword_t rowOffset = yOffset ? m_dwBufferWidth : 0;

	return _mm_set_epi32(
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 3] + rowOffset + xOffset],
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 2] + rowOffset + xOffset],
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 1] + rowOffset + xOffset],
		m_pReadBuffer32[lpTransitionTable[destPixelOffset + 0] + rowOffset + xOffset]);
}

// Straightforward implementation just to work out any issues writing the algorithm in SSE2.
// Requires widening to 32bit lanes to prevent overflowing the 16bit lanes.
// We really have 17bits of information we're working with, so it's a shame it doesn't fit neatly within 16bits,
// but that's why we're starting with a straightforward implementation, to work out issues like this!
void BitCanvas32::DoDelta_SSE2_experiment202a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 4 DWORD pixels
	//
	while (destPixelOffset + 3 < m_dwBufferLength)
	{
		const __m128i p1 = Exp202a_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 0);
		const __m128i p2 = Exp202a_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 0);
		const __m128i p3 = Exp202a_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 0, 1);
		const __m128i p4 = Exp202a_SSE2_TraditionalGather128(lpTransitionTable, destPixelOffset, 1, 1);
		const __m128i result = Exp202a_SSE2_TraditionalMathKernel(p1, p2, p3, p4);

		_mm_store_si128(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 4;
	}

	//
	// Existing scalar tail loop.
	//
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

//
// Two destination pixels per iteration.
//
// Lane layout:
//
//     A13
//     A24
//     B13
//     B24
//
__forceinline __m128i BitCanvas32::Exp203a_SSE2_PackedPairGather128(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	const dword_t a13 = lpTransitionTable[destPixelOffset + 0] + rowOffset;
	const dword_t a24 = a13 + 1;
	const dword_t b13 = lpTransitionTable[destPixelOffset + 1] + rowOffset;
	const dword_t b24 = b13 + 1;

	return _mm_set_epi32(
		m_pReadBuffer32[b24],
		m_pReadBuffer32[b13],
		m_pReadBuffer32[a24],
		m_pReadBuffer32[a13]);
}

__forceinline __m128i BitCanvas32::Exp203b_SSE2_PackedPairGather128(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	const dword_t a12_34 = lpTransitionTable[destPixelOffset + 0] + rowOffset;
	const dword_t b12_34 = lpTransitionTable[destPixelOffset + 1] + rowOffset;

	uint64_t pairA = *reinterpret_cast<uint64_t*>(&m_pReadBuffer32[a12_34]);
	uint64_t pairB = *reinterpret_cast<uint64_t*>(&m_pReadBuffer32[b12_34]);

	return _mm_set_epi64x(pairB, pairA);
}

__forceinline __m128i BitCanvas32::Exp203c_SSE2_PackedPairGather128(const PIXELMAP* lpTransitionTable, dword_t destPixelOffset, dword_t rowOffset)
{
	const dword_t a12_34 = lpTransitionTable[destPixelOffset + 0] + rowOffset;
	const dword_t b12_34 = lpTransitionTable[destPixelOffset + 1] + rowOffset;

	__m128i pairA = _mm_loadl_epi64(reinterpret_cast<__m128i*>(&m_pReadBuffer32[a12_34]));
	__m128i pairB = _mm_loadl_epi64(reinterpret_cast<__m128i*>(&m_pReadBuffer32[b12_34]));

	return _mm_or_si128(_mm_slli_si128(pairB, 8), pairA);
}


__m128i Exp203a_SSE2_PackedPairMathKernel(__m128i top, __m128i bottom)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	//
	// A13+A24
	//
	__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(top, zero), _mm_unpacklo_epi8(bottom, zero));

	//
	// B13+B24
	//
	__m128i b = _mm_add_epi16(_mm_unpackhi_epi8(top, zero), _mm_unpackhi_epi8(bottom, zero));

	//
	// Add lower pixel to upper pixel within each half.
	//
	__m128i a_hi = _mm_srli_si128(a, 8);
	__m128i a_lo = _mm_move_epi64(a);

	__m128i b_hi = _mm_srli_si128(b, 8);
	__m128i b_lo = _mm_move_epi64(b);

	__m128i pixelA = _mm_add_epi16(a_hi, a_lo);
	__m128i pixelB = _mm_add_epi16(b_hi, b_lo);

	//
	// Decay.
	//
	pixelA = _mm_mullo_epi16(pixelA, decay63);
	pixelB = _mm_mullo_epi16(pixelB, decay63);
	pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);
	pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

	//
	// Pack.
	//
	pixelA = _mm_packus_epi16(pixelA, zero);
	pixelB = _mm_packus_epi16(pixelB, zero);
	pixelB = _mm_slli_si128(pixelB, 4);

	return _mm_or_si128(pixelA, pixelB);
}

void BitCanvas32::DoDelta_SSE2_experiment203a(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 2 DWORD pixels
	//
	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const __m128i top = Exp203a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp203a_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp203a_SSE2_PackedPairMathKernel(top, bottom);
		//const __m128i result = _mm_xor_si128(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 2;
	}

	//
	// Existing scalar tail loop.
	//
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203b(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 2 DWORD pixels
	//
	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const __m128i top = Exp203b_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp203b_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp203a_SSE2_PackedPairMathKernel(top, bottom);
		//const __m128i result = _mm_xor_si128(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 2;
	}

	//
	// Existing scalar tail loop.
	//
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203c(const PIXELMAP* lpTransitionTable)
{
	dword_t destPixelOffset = 0;

	//
	// Process 2 DWORD pixels
	//
	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const __m128i top = Exp203c_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, 0);
		const __m128i bottom = Exp203c_SSE2_PackedPairGather128(lpTransitionTable, destPixelOffset, m_dwBufferWidth);
		const __m128i result = Exp203a_SSE2_PackedPairMathKernel(top, bottom);
		//const __m128i result = _mm_xor_si128(top, bottom);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 2;
	}

	//
	// Existing scalar tail loop.
	//
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}


void BitCanvas32::DoDelta_SSE2_experiment203d(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const dword_t aTop = lpTransitionTable[destPixelOffset + 0];
		const dword_t bTop = lpTransitionTable[destPixelOffset + 1];
		const dword_t aBottom = aTop + m_dwBufferWidth;
		const dword_t bBottom = bTop + m_dwBufferWidth;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aTop]));
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bTop]));

		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aBottom]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);

		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);

		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelB = _mm_mullo_epi16(pixelB, decay63);

		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		pixelB = _mm_packus_epi16(pixelB, zero);

		pixelB = _mm_slli_si128(pixelB, 4);

		__m128i result = _mm_or_si128(pixelA, pixelB);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 2;
	}

	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}


void BitCanvas32::DoDelta_SSE2_experiment203e(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const dword_t aTop = lpTransitionTable[destPixelOffset + 0];
		const dword_t aBottom = aTop + m_dwBufferWidth;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aTop]));
		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);
		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);

		const dword_t bTop = lpTransitionTable[destPixelOffset + 1];
		const dword_t bBottom = bTop + m_dwBufferWidth;
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bTop]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bBottom]));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));
		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);
		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelB = _mm_mullo_epi16(pixelB, decay63);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelB = _mm_packus_epi16(pixelB, zero);
		pixelB = _mm_slli_si128(pixelB, 4);

		__m128i result = _mm_or_si128(pixelA, pixelB);

		_mm_storel_epi64(
			reinterpret_cast<__m128i*>(
				&m_pWriteBuffer32[destPixelOffset]),
			result);

		destPixelOffset += 2;
	}

	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203f_d(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const dword_t aTop = lpTransitionTable[destPixelOffset + 0];
		const dword_t bTop = lpTransitionTable[destPixelOffset + 1];
		const dword_t aBottom = aTop + m_dwBufferWidth;
		const dword_t bBottom = bTop + m_dwBufferWidth;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aTop]));
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bTop]));

		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aBottom]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);

		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);

		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelB = _mm_mullo_epi16(pixelB, decay63);

		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		pixelB = _mm_packus_epi16(pixelB, zero);

		m_pWriteBuffer32[destPixelOffset] = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		m_pWriteBuffer32[destPixelOffset+1] = _mm_cvtsi128_si32(pixelB); // take the low 32bits

		destPixelOffset += 2;
	}

	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203f_e(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < m_dwBufferLength)
	{
		const dword_t aTop = lpTransitionTable[destPixelOffset];
		const dword_t aBottom = aTop + m_dwBufferWidth;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aTop]));
		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[aBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);
		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		m_pWriteBuffer32[destPixelOffset] = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		++destPixelOffset;

		const dword_t bTop = lpTransitionTable[destPixelOffset];
		const dword_t bBottom = bTop + m_dwBufferWidth;
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bTop]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&m_pReadBuffer32[bBottom]));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));
		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);
		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelB = _mm_mullo_epi16(pixelB, decay63);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelB = _mm_packus_epi16(pixelB, zero);
		m_pWriteBuffer32[destPixelOffset] = _mm_cvtsi128_si32(pixelB); // take the low 32bits
		++destPixelOffset;
	}

	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203f_d_local(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < bufferLength)
	{
		const dword_t aTop = lpTransitionTable[destPixelOffset + 0];
		const dword_t bTop = lpTransitionTable[destPixelOffset + 1];
		const dword_t aBottom = aTop + widthPixels;
		const dword_t bBottom = bTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bTop]));

		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);

		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);

		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelB = _mm_mullo_epi16(pixelB, decay63);

		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		pixelB = _mm_packus_epi16(pixelB, zero);

		writeBase[destPixelOffset] = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		writeBase[destPixelOffset+1] = _mm_cvtsi128_si32(pixelB); // take the low 32bits

		destPixelOffset += 2;
	}

	//Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203f_e_local(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < bufferLength)
	{
		const dword_t aTop = lpTransitionTable[destPixelOffset];
		const dword_t aBottom = aTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);
		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		writeBase[destPixelOffset] = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		++destPixelOffset;

		const dword_t bTop = lpTransitionTable[destPixelOffset];
		const dword_t bBottom = bTop + widthPixels;
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bTop]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bBottom]));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));
		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);
		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelB = _mm_mullo_epi16(pixelB, decay63);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelB = _mm_packus_epi16(pixelB, zero);
		writeBase[destPixelOffset] = _mm_cvtsi128_si32(pixelB); // take the low 32bits
		++destPixelOffset;
	}

	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203f_d_loc_p(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < bufferLength)
	{
		const dword_t aTop = *pTransition++;
		const dword_t bTop = *pTransition++;
		const dword_t aBottom = aTop + widthPixels;
		const dword_t bBottom = bTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bTop]));

		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);

		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);

		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelB = _mm_mullo_epi16(pixelB, decay63);

		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		pixelB = _mm_packus_epi16(pixelB, zero);

		*pWrite++ = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		*pWrite++ = _mm_cvtsi128_si32(pixelB); // take the low 32bits

		destPixelOffset += 2;
	}
}

void BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t destPixelOffset = 0;

	while (destPixelOffset + 1 < bufferLength)
	{
		const dword_t aTop = *pTransition++;
		const dword_t aBottom = aTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);
		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		*pWrite++ = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		++destPixelOffset;

		const dword_t bTop = *pTransition++;
		const dword_t bBottom = bTop + widthPixels;
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bTop]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bBottom]));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));
		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);
		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelB = _mm_mullo_epi16(pixelB, decay63);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelB = _mm_packus_epi16(pixelB, zero);
		*pWrite++ = _mm_cvtsi128_si32(pixelB); // take the low 32bits
		++destPixelOffset;
	}

	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p2(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t destPixelOffset = 0;

	while (destPixelOffset < bufferLength)
	{
		const dword_t aTop = *pTransition++;
		const dword_t aBottom = aTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);
		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		*pWrite++ = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		++destPixelOffset;
	}
}

void BitCanvas32::DoDelta_SSE2_experiment203f_d_loc_p3(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength;

	while (pWrite < pWriteEnd)
	{
		const dword_t aTop = *pTransition++;
		const dword_t bTop = *pTransition++;
		const dword_t aBottom = aTop + widthPixels;
		const dword_t bBottom = bTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bTop]));

		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);

		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);

		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelB = _mm_mullo_epi16(pixelB, decay63);

		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		pixelB = _mm_packus_epi16(pixelB, zero);

		*pWrite++ = _mm_cvtsi128_si32(pixelA); // take the low 32bits
		*pWrite++ = _mm_cvtsi128_si32(pixelB); // take the low 32bits
	}
}

void BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p3(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength;

	while (pWrite < pWriteEnd)
	{
		const dword_t aTop = *pTransition++;
		const dword_t aBottom = aTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);
		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		*pWrite++ = _mm_cvtsi128_si32(pixelA); // take the low 32bits

		const dword_t bTop = *pTransition++;
		const dword_t bBottom = bTop + widthPixels;
		__m128i bTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bTop]));
		__m128i bBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[bBottom]));
		__m128i b = _mm_add_epi16(_mm_unpacklo_epi8(bTopPair, zero), _mm_unpacklo_epi8(bBottomPair, zero));
		__m128i bHi = _mm_srli_si128(b, 8);
		__m128i bLo = _mm_move_epi64(b);
		__m128i pixelB = _mm_add_epi16(bHi, bLo);

		pixelB = _mm_mullo_epi16(pixelB, decay63);
		pixelB = _mm_srli_epi16(pixelB, DECAY_SHIFT + 2);

		pixelB = _mm_packus_epi16(pixelB, zero);
		*pWrite++ = _mm_cvtsi128_si32(pixelB); // take the low 32bits
	}

	//Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

void BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p4(const PIXELMAP* lpTransitionTable)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i decay63 = _mm_set1_epi16(63);

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength;

	while (pWrite < pWriteEnd)
	{
		const dword_t aTop = *pTransition++;
		const dword_t aBottom = aTop + widthPixels;

		//
		// Load PackedPairs directly.
		//
		__m128i aTopPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aTop]));
		__m128i aBottomPair = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[aBottom]));

		//
		// Operate immediately.
		//
		__m128i a = _mm_add_epi16(_mm_unpacklo_epi8(aTopPair, zero), _mm_unpacklo_epi8(aBottomPair, zero));

		//
		// Reduce pixel13 + pixel24.
		//
		__m128i aHi = _mm_srli_si128(a, 8);
		__m128i aLo = _mm_move_epi64(a);
		__m128i pixelA = _mm_add_epi16(aHi, aLo);

		pixelA = _mm_mullo_epi16(pixelA, decay63);
		pixelA = _mm_srli_epi16(pixelA, DECAY_SHIFT + 2);

		pixelA = _mm_packus_epi16(pixelA, zero);
		*pWrite++ = _mm_cvtsi128_si32(pixelA); // take the low 32bits
	}
}

// Exp204a
void BitCanvas32::DoDelta_AVX2_experiment204a(const PIXELMAP* lpTransitionTable)
{
	const __m256i decay63 = _mm256_set1_epi16(63);
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength;

	do
	{
		//
		// Gather four PackedPairs.
		//
		const __m128i pixel1Indices32 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(lpTransitionTable));

		lpTransitionTable += 2;

		const __m256i pixel1Indices64 = _mm256_cvtepu32_epi64(pixel1Indices32);
		const __m256i pixel3Indices64 = _mm256_add_epi64(pixel1Indices64, _mm256_set1_epi64x(widthPixels));

		const __m256i pixels_12_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), pixel1Indices64, 4);
		const __m256i pixels_34_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), pixel3Indices64, 4);

		//
		// Exp204a:
		// Use only the lower 128 bits
		// (two PackedPairs -> two output pixels).
		//
		const __m128i pixels_12_narrow = _mm256_castsi256_si128(pixels_12_raw);
		const __m128i pixels_34_narrow = _mm256_castsi256_si128(pixels_34_raw);

		//
		// Exp0_Human2 arithmetic, widened to AVX2.
		//
		const __m256i pixels_12 = _mm256_cvtepu8_epi16(pixels_12_narrow); /* unpack pixels 12 */
		const __m256i pixels_34 = _mm256_cvtepu8_epi16(pixels_34_narrow); /* unpack pixels 34 */

		__m256i pixel_sum_13_24 = _mm256_add_epi16(pixels_12, pixels_34); /* sum pixel rows (1+3, and 2+4) */
		__m256i high_bits_sum_13 = _mm256_srli_si256(pixel_sum_13_24, 8); // take the high 64bits, pixels 1&3 (shift right 8 bytes)

		//low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits

		__m256i result_pixels = _mm256_add_epi16(pixel_sum_13_24/*low_bits_sum_24*/, high_bits_sum_13); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		result_pixels = _mm256_mullo_epi16(result_pixels, decay63);
		result_pixels = _mm256_srli_epi16(result_pixels, DECAY_SHIFT + 2);

		// result = {A, B, C, D, I, J, K, L, E, F, G, H, M, N, O, P}
		//
		// permute to {A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P}
		__m256i resultPermuted = _mm256_permute4x64_epi64(result_pixels, _MM_SHUFFLE(3, 1, 2, 0));
		const __m128i result16 = _mm256_castsi256_si128(resultPermuted);
		const __m128i result8 = _mm_packus_epi16(result16, _mm_setzero_si128()); /* pack the average back into 32bit pixel format */

		// Write TWO output pixels.
		_mm_storel_epi64(reinterpret_cast<__m128i*>(pWrite), result8);

		pWrite += 2;

	} while (pWrite < pWriteEnd);
}

// Exp204b
void BitCanvas32::DoDelta_AVX2_experiment204b(const PIXELMAP* lpTransitionTable)
{
	const __m256i decay63 = _mm256_set1_epi16(63);
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength;

	do
	{
		//
		// Gather four PackedPairs.
		//
		const __m128i pixel1Indices32 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(lpTransitionTable));

		lpTransitionTable += 4;

		const __m256i pixel1Indices64 = _mm256_cvtepu32_epi64(pixel1Indices32);
		const __m256i pixel3Indices64 = _mm256_add_epi64(pixel1Indices64, _mm256_set1_epi64x(widthPixels));

		const __m256i pixels_12_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), pixel1Indices64, 4);
		const __m256i pixels_34_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), pixel3Indices64, 4);

		//
		// Split the gathered data into two 128-bit halves.
		//
		const __m128i topLo128 = _mm256_castsi256_si128(pixels_12_raw);
		const __m128i topHi128 = _mm256_extracti128_si256(pixels_12_raw, 1);

		const __m128i bottomLo128 = _mm256_castsi256_si128(pixels_34_raw);
		const __m128i bottomHi128 = _mm256_extracti128_si256(pixels_34_raw, 1);

		//
		// Process first two PackedPairs.
		//
		__m256i resultLo = _mm256_add_epi16(
				_mm256_cvtepu8_epi16(topLo128),
				_mm256_cvtepu8_epi16(bottomLo128)); /* sum pixel rows (1+3, and 2+4) */

		resultLo = _mm256_add_epi16(resultLo, _mm256_srli_si256(resultLo, 8)); /* sum the 2 sums */
		resultLo = _mm256_mullo_epi16(resultLo, decay63);
		resultLo = _mm256_srli_epi16(resultLo, DECAY_SHIFT + 2);

		//
		// Process second two PackedPairs.
		//
		__m256i resultHi = _mm256_add_epi16(
				_mm256_cvtepu8_epi16(topHi128),
				_mm256_cvtepu8_epi16(bottomHi128)); /* sum pixel rows (1+3, and 2+4) */

		resultHi = _mm256_add_epi16(resultHi, _mm256_srli_si256(resultHi, 8)); /* sum the 2 sums */
		resultHi = _mm256_mullo_epi16(resultHi, decay63);
		resultHi = _mm256_srli_epi16(resultHi, DECAY_SHIFT + 2);

		// result = {A, B, C, D, I, J, K, L, E, F, G, H, M, N, O, P}
		//
		// permute to {A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P}
		//
		// Permute so the valid pixels occupy
		// the first two qwords of each register.
		//
		const __m256i resultLoPermuted = _mm256_permute4x64_epi64(resultLo, _MM_SHUFFLE(3, 1, 2, 0));
		const __m256i resultHiPermuted = _mm256_permute4x64_epi64(resultHi, _MM_SHUFFLE(3, 1, 2, 0));

		const __m128i resultLo16 = _mm256_castsi256_si128(resultLoPermuted);
		const __m128i resultHi16 = _mm256_castsi256_si128(resultHiPermuted);

		const __m128i result8 = _mm_packus_epi16(resultLo16, resultHi16); /* pack the average back into 32bit pixel format */

		// Write FOUR output pixels.
		_mm_storeu_si128(reinterpret_cast<__m128i*>(pWrite), result8);

		pWrite += 4;

	} while (pWrite < pWriteEnd);
}

// Exp204c
void BitCanvas32::DoDelta_AVX2_experiment204c(const PIXELMAP* lpTransitionTable)
{
	const __m256i decay63 = _mm256_set1_epi16(63);
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength;

	do
	{
		//
		// Gather four PackedPairs.
		//
		const __m128i pixel1Indices32 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(lpTransitionTable));

		lpTransitionTable += 4;

		const __m256i pixel1Indices64 = _mm256_cvtepu32_epi64(pixel1Indices32);
		const __m256i pixel3Indices64 = _mm256_add_epi64(pixel1Indices64, _mm256_set1_epi64x(widthPixels));

		const __m256i pixels_12_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), pixel1Indices64, 4);
		const __m256i pixels_34_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), pixel3Indices64, 4);

		//
		// Split the gathered data into two 128-bit halves.
		//
		const __m128i topLo128 = _mm256_castsi256_si128(pixels_12_raw);
		const __m128i topHi128 = _mm256_extracti128_si256(pixels_12_raw, 1);

		const __m128i bottomLo128 = _mm256_castsi256_si128(pixels_34_raw);
		const __m128i bottomHi128 = _mm256_extracti128_si256(pixels_34_raw, 1);

		//
		// Process first two PackedPairs.
		//
		__m256i resultLo = _mm256_add_epi16(
				_mm256_cvtepu8_epi16(topLo128),
				_mm256_cvtepu8_epi16(bottomLo128)); /* sum pixel rows (1+3, and 2+4) */

		resultLo = _mm256_add_epi16(resultLo, _mm256_srli_si256(resultLo, 8)); /* sum the 2 sums */
		const __m256i decay_scale = _mm256_set1_epi16(16128); // 16128 = 63 * 256
		resultLo = _mm256_mulhi_epu16(resultLo, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		//
		// Process second two PackedPairs.
		//
		__m256i resultHi = _mm256_add_epi16(
				_mm256_cvtepu8_epi16(topHi128),
				_mm256_cvtepu8_epi16(bottomHi128)); /* sum pixel rows (1+3, and 2+4) */

		resultHi = _mm256_add_epi16(resultHi, _mm256_srli_si256(resultHi, 8)); /* sum the 2 sums */
		resultHi = _mm256_mulhi_epu16(resultHi, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		//
		// Permute so the valid pixels occupy
		// the first two qwords of each register.
		//
		__m256i result16 = _mm256_packus_epi16(resultLo, resultHi); /* pack the average back into 32bit pixel format */
		const __m256i indices = _mm256_setr_epi32(0, 4, 2, 6, 1, 5, 3, 7);
		result16 = _mm256_permutevar8x32_epi32(result16, indices);

		// Write FOUR output pixels.
		_mm_storeu_si128(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(result16));

		pWrite += 4;

	} while (pWrite < pWriteEnd);
}

// Exp204d: PATHOLOGICALLY BAD
//Failed implementation.
//
//Compiler generated pathological
//code from extract / rebuild pattern.
void BitCanvas32::DoDelta_AVX2_experiment204d(const PIXELMAP* lpTransitionTable)
{
	const __m256i m_zero = _mm256_setzero_si256();
	const __m256i decay_scale = _mm256_set1_epi16(16128); // 16128 = 63 * 256
	__m256i pixel_sum_13_24;
	__m256i px12;
	__m256i px34;
	__m256i high_bits_sum_13;
	__m256i low_bits_sum_24;
	__m256i final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	do
	{
		//
		// Gather four PackedPairs. (two tops, two bottoms)
		//
		const __m128i pixel1Indices32 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(pTransition));

		pTransition += 2;

		// Expand: PP1 PP2
		// to: PP1 PP2 PP1+width PP2+width
		const __m256i pixel1Indices64 = _mm256_cvtepu32_epi64(pixel1Indices32);
		const __m256i gatherIndices =
			_mm256_set_epi64x(
				_mm256_extract_epi32(pixel1Indices64, 2) + widthPixels,
				_mm256_extract_epi32(pixel1Indices64, 2),
				_mm256_extract_epi32(pixel1Indices64, 0) + widthPixels,
				_mm256_extract_epi32(pixel1Indices64, 0));

		const __m256i pixels_1234_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), gatherIndices, 4);

		//
		// Split the gathered data into two 128-bit halves.
		//
		px12 = _mm256_unpacklo_epi8(pixels_1234_raw, m_zero); /* unpack pixels 12 */
		px34 = _mm256_unpackhi_epi8(pixels_1234_raw, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm256_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm256_srli_si256(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm256_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm256_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm256_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		const __m256i indices = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
		final_pixel = _mm256_permutevar8x32_epi32(final_pixel, indices);
		//
		// Two output pixels.
		//
		_mm_storeu_si64(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(final_pixel));

		pWrite += 2;

	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 2));
}

// Original idea was to use _mm256_extracti128_si256 instead of _mm256_unpackhi_epi8,
// but that means the values are not unpacked!
//
// PIVOT! Exp204d uses scalar math. Exp204e uses SIMD math to add the transition-table
void BitCanvas32::DoDelta_AVX2_experiment204e(const PIXELMAP* lpTransitionTable)
{
	const __m256i m_zero = _mm256_setzero_si256();
	const __m256i decay_scale = _mm256_set1_epi16(16128); // 16128 = 63 * 256
	__m256i pixel_sum_13_24;
	__m256i px12;
	__m256i px34;
	__m256i high_bits_sum_13;
	__m256i low_bits_sum_24;
	__m256i final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	do
	{
		//
		// Gather four PackedPairs. (two tops, two bottoms)
		//
		const __m128i pixel1Indices32 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(pTransition));

		pTransition += 2;

		// Expand: PP1 PP2
		// to: PP1 PP2 PP1+width PP2+width
		const __m256i pixel1Indices64 = _mm256_cvtepu32_epi64(pixel1Indices32);
		const __m256i duplicated = _mm256_permute4x64_epi64(pixel1Indices64, _MM_SHUFFLE(1, 1, 0, 0));
		const __m256i gatherIndices = _mm256_add_epi64(duplicated, _mm256_set_epi64x(widthPixels, 0, widthPixels, 0));

		const __m256i pixels_1234_raw = _mm256_i64gather_epi64(reinterpret_cast<const long long*>(readBase), gatherIndices, 4);

		//
		// Split the gathered data into two 128-bit halves.
		//
		px12 = _mm256_unpacklo_epi8(pixels_1234_raw, m_zero); /* unpack pixels 12 */
		px34 = _mm256_unpackhi_epi8(pixels_1234_raw, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm256_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm256_srli_si256(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm256_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm256_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm256_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		const __m256i indices = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
		final_pixel = _mm256_permutevar8x32_epi32(final_pixel, indices);
		//
		// Two output pixels.
		//
		_mm_storeu_si64(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(final_pixel));

		pWrite += 2;

	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 2));
}

//
// @brief First AVX512 dense-Arithmetic experiment.
//
//     Gather eight PackedPairs (16 source pixels),
//     directly permute the first five PackedPairs
//     into the Arithmetic format, and produce
//     five output pixels per iteration.
//
//     Uses AVX512 Bytewise Permute to construct
//     16-bit Arithmetic lanes directly from the
//     gathered source data, eliminating the
//     unpack/widen stage used by previous SSE2
//     and AVX2 experiments.
//
//     Arithmetic layout:
//
//         R0 0 R1 0 G0 0 G1 0 B0 0 B1 0
//         R2 0 R3 0 G2 0 G3 0 B2 0 B3 0
//         ...
//
//     Horizontal reduction uses
//     _mm512_madd_epi16().
//
//     Three of the eight gathered PackedPairs
//     are intentionally discarded. Future
//     experiments may reuse these values via
//     a sliding-window Gather strategy to
//     increase Gather utilization.
void BitCanvas32::DoDelta_AVX512_experiment205a(const PIXELMAP* lpTransitionTable)
{
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength;

	const __m512i decay63 = _mm512_set1_epi16(63);

		// Permute directly into Arithmetic lanes:
		//
		// R0 A0 R1 A0 G0 A0 G1 A0 B0 A0 B1 A0
		// R2 A0 R3 A0 G2 A0 G3 A0 B2 A0 B3 A0
		// R4 A0 R5 A0 G4 A0 G5 A0 B4 A0 B5 A0
		// R6 A0 R7 A0 G6 A0 G7 A0 B6 A0 B7 A0
		// R8 A0 R9 A0 G8 A0 G9 A0 B8 A0 B9 A0
		// A0 A0 A0 A0
	const __m512i permuteIndices =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
			3, 28, 3, 24, 3, 29, 3, 25, 3, 30, 3, 26, // P7-P6
			3, 20, 3, 16, 3, 21, 3, 17, 3, 22, 3, 18, // P5-P4
			3, 12, 3, 8, 3, 13, 3, 9, 3, 14, 3, 10, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	do
	{
		//
		// Gather 8 PackedPairs.
		// Use only first 5.
		//
		const __m256i transitionIndices32 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(lpTransitionTable));

		lpTransitionTable += 5;

		const __m512i transitionIndices64 = _mm512_cvtepu32_epi64(transitionIndices32);
		const __m512i bottomIndices64 = _mm512_add_epi64(transitionIndices64, _mm512_set1_epi64(widthPixels));

		__m512i pixels_12 = _mm512_i64gather_epi64(transitionIndices64, readBase, 4);
		__m512i pixels_34 = _mm512_i64gather_epi64(bottomIndices64, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		const __m512i pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_12); /* unpack pixels 12 */
		const __m512i pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_34); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		const __m512i ones = _mm512_set1_epi16(1);
		__m512i final_pixel = _mm512_madd_epi16(pixel_sum_13_24, ones);

		/* decay the buffer (ie: make it slightly darker than the average) */
		final_pixel = _mm512_mullo_epi16(final_pixel, decay63);
		final_pixel = _mm512_srli_epi16(final_pixel, DECAY_SHIFT + 2);

		const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel);

		//
		// Five output pixels.
		//
		memcpy(pWrite, &result8, 20);
		pWrite += 5;

	} while (pWrite < pWriteEnd);
}

__forceinline void Process5PackedPairs(__m512i pixels_12, __m512i pixels_34, dword_t* &pWrite)
{
	const __m512i decay63 = _mm512_set1_epi16(63);

	// Permute directly into Arithmetic lanes:
	//
	// R0 A0 R1 A0 G0 A0 G1 A0 B0 A0 B1 A0
	// R2 A0 R3 A0 G2 A0 G3 A0 B2 A0 B3 A0
	// R4 A0 R5 A0 G4 A0 G5 A0 B4 A0 B5 A0
	// R6 A0 R7 A0 G6 A0 G7 A0 B6 A0 B7 A0
	// R8 A0 R9 A0 G8 A0 G9 A0 B8 A0 B9 A0
	// A0 A0 A0 A0
//const __m512i permuteIndices =
//	_mm512_set_epi8(
//		2, 3, 6, 3, 1, 3, 5, 3, 0, 3, 4, 3, // P0-P1
//		10, 3, 14, 3, 9, 3, 13, 3, 8, 3, 12, 3, // P2-P3
//		18, 3, 22, 3, 17, 3, 21, 3, 16, 3, 20, 3, // P4-P5
//		26, 3, 30, 3, 25, 3, 29, 3, 24, 3, 28, 3, // P6-P7
//		34, 3, 38, 3, 33, 3, 37, 3, 32, 3, 36, 3, // P8-P9
//		3, 3, 3, 3 // XX-XX
//	);
	const __m512i permuteIndices =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
			3, 28, 3, 24, 3, 29, 3, 25, 3, 30, 3, 26, // P7-P6
			3, 20, 3, 16, 3, 21, 3, 17, 3, 22, 3, 18, // P5-P4
			3, 12, 3, 8, 3, 13, 3, 9, 3, 14, 3, 10, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);

	//const __m512i permuteStoreIndices =
	//	_mm512_set_epi8(
	//		8, 4, 0, 1, 20, 16, 12, 1, 32, 28, 24, 1, 44, 40, 36, 1, 56, 52, 48, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
	//	);
	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	const __m512i pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_12); /* unpack pixels 12 */
	const __m512i pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_34); /* unpack pixels 34 */

	//
	// Sum all 4 source pixels.
	//
	__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
	const __m512i ones = _mm512_set1_epi16(1);
	__m512i final_pixel = _mm512_madd_epi16(pixel_sum_13_24, ones);

	/* decay the buffer (ie: make it slightly darker than the average) */
	final_pixel = _mm512_mullo_epi16(final_pixel, decay63);
	final_pixel = _mm512_srli_epi16(final_pixel, DECAY_SHIFT + 2);

	const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel);

	//
	// Five output pixels.
	//
	memcpy(pWrite, &result8, 20);
	pWrite += 5;
}

//Gather 8, use 5, save 3.
//Gather 8, use 2 + 3, save 6.
//Gather 0, use 5, discard the remaining 1 pixel.
//REPEAT. (15 pixel cycle)

/** @brief AVX512 PackedPair SlidingWindow3StageVariant

    Reuse excess PackedPairs across
    iterations to increase Gather
    utilization.

    Gather utilization improves from:

        62.5%

    to:

        93.75%

    using a repeating 3-stage cycle.
*/
void BitCanvas32::DoDelta_AVX512_experiment206a(const PIXELMAP* lpTransitionTable)
{
	const PIXELMAP* pTransition = lpTransitionTable;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength;

	//
	// Carries are stored as raw PackedPairs.
	//
	__m512i carryTop;
	__m512i carryBottom;

	//
	// lane indices used with _mm512_permutex2var_epi64()
	//
	const __m512i stage1Indices =
		_mm512_set_epi64(
			0, 0, 0,
			9, 8,      // gather PP9 PP8
			7, 6, 5    // carry PP7 PP6 PP5
		);

	do
	{
		//
		// ============================================================
		// Stage 0
		//
		// Gather 8
		// Use    5
		// Save   3
		// ============================================================
		//

		const __m256i indices32_stage0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage0 = _mm512_cvtepu32_epi64(indices32_stage0);
		const __m512i bottomIndices64_stage0 = _mm512_add_epi64(indices64_stage0, _mm512_set1_epi64(widthPixels));

		const __m512i gatherTop0 = _mm512_i64gather_epi64(indices64_stage0, readBase, 4);
		const __m512i gatherBottom0 = _mm512_i64gather_epi64(bottomIndices64_stage0, readBase, 4);

		pTransition += 8;

		//
		// PP0 PP1 PP2 PP3 PP4
		//
		Process5PackedPairs(gatherTop0, gatherBottom0, pWrite);

		//
		// Save:
		// PP5 PP6 PP7
		//
		carryTop = gatherTop0;
		carryBottom = gatherBottom0;


		//
		// ============================================================
		// Stage 1
		//
		// Saved 3 + Gathered 2
		// Use    5
		// Save   6
		// ============================================================
		//

		const __m256i indices32_stage1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage1 = _mm512_cvtepu32_epi64(indices32_stage1);
		const __m512i bottomIndices64_stage1 = _mm512_add_epi64(indices64_stage1, _mm512_set1_epi64(widthPixels));
		const __m512i gatherTop1 = _mm512_i64gather_epi64(indices64_stage1, readBase, 4);
		const __m512i gatherBottom1 = _mm512_i64gather_epi64(bottomIndices64_stage1, readBase, 4);

		pTransition += 7;

		//
		// Build:
		//
		// PP5 PP6 PP7 PP8 PP9
		//
		const __m512i workingTop1 = _mm512_permutex2var_epi64(carryTop, stage1Indices, gatherTop1);
		const __m512i workingBottom1 = _mm512_permutex2var_epi64(carryBottom, stage1Indices, gatherBottom1);

		Process5PackedPairs(workingTop1, workingBottom1, pWrite);

		//
		// Save gatherTop1/gatherBottom1
		// for Stage 2.
		//
		carryTop = gatherTop1;
		carryBottom = gatherBottom1;


		//
		// ============================================================
		// Stage 2
		//
		// Use    PP10 PP11 PP12 PP13 PP14
		// Discard PP15
		// ============================================================
		//
		// Assumes gatherTop1 contained:
		//
		// PP8 PP9 PP10 PP11 PP12 PP13 PP14 PP15
		//
		// Need:
		//
		// PP10 PP11 PP12 PP13 PP14
		//

		const __m512i stage2Indices =
			_mm512_set_epi64(
				0, 0, 0,
				6, 5, 4, 3, 2);

		const __m512i workingTop2 = _mm512_permutexvar_epi64(stage2Indices, carryTop);
		const __m512i workingBottom2 = _mm512_permutexvar_epi64(stage2Indices, carryBottom);

		Process5PackedPairs(workingTop2, workingBottom2, pWrite);
	} while (pWrite + 14 < pWriteEnd);

	dword_t destPixelOffset = bufferLength - (bufferLength % 15);
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}


// Exp206b : Test to determine if the cause of teh high-variance is reusing the same INDEX value MANY times in the same Bytewise-Permute
__forceinline void Process5PackedPairs_UNIQUE_INDEX_MASKED_ZEROS(__m512i pixels_12, __m512i pixels_34, dword_t*& pWrite)
{
	const __m512i decay63 = _mm512_set1_epi16(63);

	// Permute directly into Arithmetic lanes:
	//
	// R0 A0 R1 A0 G0 A0 G1 A0 B0 A0 B1 A0
	// R2 A0 R3 A0 G2 A0 G3 A0 B2 A0 B3 A0
	// R4 A0 R5 A0 G4 A0 G5 A0 B4 A0 B5 A0
	// R6 A0 R7 A0 G6 A0 G7 A0 B6 A0 B7 A0
	// R8 A0 R9 A0 G8 A0 G9 A0 B8 A0 B9 A0
	// A0 A0 A0 A0
	//const __m512i permuteIndices =
	//	_mm512_set_epi8(
	//		3, 3, 3, 3,  // XX-XX
	//		3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
	//		3, 28, 3, 24, 3, 29, 3, 25, 3, 30, 3, 26, // P7-P6
	//		3, 20, 3, 16, 3, 21, 3, 17, 3, 22, 3, 18, // P5-P4
	//		3, 12, 3, 8, 3, 13, 3, 9, 3, 14, 3, 10, // P3-P2
	//		3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
	//	);
	// The zeros: 3, 7, 11, 15, 19, 23, 27, 31, 35, 39, ... 43, 47, 51, 55, 59, 63
	// There are 5*6 slots that we needs zeros.
	// YES Tactic1: EVENLY DISTRIBUTE the remaining indexes, and "AND-mask" the values to ZERO.
	// NO Tactic2: EVENLY DISTRIBUTE the 16 actual zero values across the 30 slots (no more than 2 instances index; EQUIVALENT TO BitCanvas8).
	const __m512i permuteIndices =
		_mm512_set_epi8(
			40, 41, 42, 44,  // XX-XX (discarded, so do not matter, can be anything, but 40, 41, 42, 44 are unused)
			45, 36, 62, 32, 61, 37, 60, 33, 58, 38, 57, 34, // P9-P8
			56, 28, 54, 24, 53, 29, 52, 25, 50, 30, 49, 26, // P7-P6
			48, 20, 46, 16, 63, 21, 59, 17, 55, 22, 51, 18, // P5-P4
			47, 12, 43, 8, 39, 13, 35, 9, 31, 14, 27, 10, // P3-P2
			23, 4, 19, 0, 15, 5, 11, 1, 7, 6, 3, 2 // P1-P0
		);

	//const __m512i permuteStoreIndices =
	//	_mm512_set_epi8(
	//		1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	//		48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
	//	);
	// Pick ANY other values for the 1's, as those are DISCARDED anyway!
	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			63, 62, 61, 60, 59, 58, 57, 55, 54, 53, 51, 50, 49, 47, 46, 45, 43, 42, 41, 39, 38, 37, 35, 34, 33, 31, 30, 29, 27, 26, 25, 23, 22, 21, 19, 18, 17, 15, 14, 13, 11, 10, 9, 7, 6,
			48, 52, 56, 5, 36, 40, 44, 3, 24, 28, 32, 2, 12, 16, 20, 1, 0, 4, 8
		);

	const __m512i zero_mask = _mm512_set1_epi16(0x00FF);
	const __m512i pixels_12_unpacked = _mm512_and_si512(_mm512_permutexvar_epi8(permuteIndices, pixels_12), zero_mask); /* unpack pixels 12 */
	const __m512i pixels_34_unpacked = _mm512_and_si512(_mm512_permutexvar_epi8(permuteIndices, pixels_34), zero_mask); /* unpack pixels 34 */


	//
	// Sum all 4 source pixels.
	//
	__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
	const __m512i ones = _mm512_set1_epi16(1);
	__m512i final_pixel = _mm512_madd_epi16(pixel_sum_13_24, ones);

	/* decay the buffer (ie: make it slightly darker than the average) */
	final_pixel = _mm512_mullo_epi16(final_pixel, decay63);
	final_pixel = _mm512_srli_epi16(final_pixel, DECAY_SHIFT + 2);

	const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel);

	//
	// Five output pixels.
	//
	memcpy(pWrite, &result8, 20);
	pWrite += 5;
}

// Exp206c : Test to determine if the cause of teh high-variance is reusing the same INDEX value MANY times in the same Bytewise-Permute
// AVOID THE EXTRA AND-MASK STEP
__forceinline void Process5PackedPairs_DUPLICATED_ZERO_INDEX(__m512i pixels_12, __m512i pixels_34, dword_t*& pWrite)
{
	const __m512i decay63 = _mm512_set1_epi16(63);

	// Permute directly into Arithmetic lanes:
	//
	// R0 A0 R1 A0 G0 A0 G1 A0 B0 A0 B1 A0
	// R2 A0 R3 A0 G2 A0 G3 A0 B2 A0 B3 A0
	// R4 A0 R5 A0 G4 A0 G5 A0 B4 A0 B5 A0
	// R6 A0 R7 A0 G6 A0 G7 A0 B6 A0 B7 A0
	// R8 A0 R9 A0 G8 A0 G9 A0 B8 A0 B9 A0
	// A0 A0 A0 A0
	//const __m512i permuteIndices =
	//	_mm512_set_epi8(
	//		3, 3, 3, 3,  // XX-XX
	//		3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
	//		3, 28, 3, 24, 3, 29, 3, 25, 3, 30, 3, 26, // P7-P6
	//		3, 20, 3, 16, 3, 21, 3, 17, 3, 22, 3, 18, // P5-P4
	//		3, 12, 3, 8, 3, 13, 3, 9, 3, 14, 3, 10, // P3-P2
	//		3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
	//	);
	// The zeros: 3, 7, 11, 15, 19, 23, 27, 31, 35, 39, ... 43, 47, 51, 55, 59, 63
	// There are 5*6 slots that we needs zeros.
	// NO Tactic1: EVENLY DISTRIBUTE the remaining indexes, and "AND-mask" the values to ZERO.
	// YES Tactic2: EVENLY DISTRIBUTE the 16 actual zero values across the 30 slots (no more than 2 instances index; EQUIVALENT TO BitCanvas8).
	const __m512i permuteIndices =
		_mm512_set_epi8(
			40, 41, 42, 44,  // XX-XX (discarded, so do not matter, can be anything, but 40, 41, 42, 44 are unused)
			55, 36, 51, 32, 47, 37, 43, 33, 39, 38, 35, 34, // P9-P8
			31, 28, 27, 24, 23, 29, 19, 25, 15, 30, 11, 26, // P7-P6
			7, 20, 3, 16, 63, 21, 59, 17, 55, 22, 51, 18, // P5-P4
			47, 12, 43, 8, 39, 13, 35, 9, 31, 14, 27, 10, // P3-P2
			23, 4, 19, 0, 15, 5, 11, 1, 7, 6, 3, 2 // P1-P0
		);

	//const __m512i permuteStoreIndices =
	//	_mm512_set_epi8(
	//		1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	//		48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
	//	);
	// Pick ANY other values for the 1's, as those are DISCARDED anyway!
	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			63, 62, 61, 60, 59, 58, 57, 55, 54, 53, 51, 50, 49, 47, 46, 45, 43, 42, 41, 39, 38, 37, 35, 34, 33, 31, 30, 29, 27, 26, 25, 23, 22, 21, 19, 18, 17, 15, 14, 13, 11, 10, 9, 7, 6,
			48, 52, 56, 5, 36, 40, 44, 3, 24, 28, 32, 2, 12, 16, 20, 1, 0, 4, 8
		);

	const __m512i pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_12); /* unpack pixels 12 */
	const __m512i pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_34); /* unpack pixels 34 */

	//
	// Sum all 4 source pixels.
	//
	__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
	const __m512i ones = _mm512_set1_epi16(1);
	__m512i final_pixel = _mm512_madd_epi16(pixel_sum_13_24, ones);

	/* decay the buffer (ie: make it slightly darker than the average) */
	final_pixel = _mm512_mullo_epi16(final_pixel, decay63);
	final_pixel = _mm512_srli_epi16(final_pixel, DECAY_SHIFT + 2);

	const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel);

	//
	// Five output pixels.
	//
	memcpy(pWrite, &result8, 20);
	pWrite += 5;
}

// Exp206b : Test to determine if the cause of teh high-variance is reusing the same INDEX value MANY times in the same Bytewise-Permute
void BitCanvas32::DoDelta_AVX512_experiment206b(const PIXELMAP* lpTransitionTable)
{
	const PIXELMAP* pTransition = lpTransitionTable;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength - 0;

	//
	// Carries are stored as raw PackedPairs.
	//
	__m512i carryTop;
	__m512i carryBottom;

	//
	// lane indices used with _mm512_permutex2var_epi64()
	//
	const __m512i stage1Indices =
		_mm512_set_epi64(
			0, 0, 0,
			9, 8,      // gather PP9 PP8
			7, 6, 5    // carry PP7 PP6 PP5
		);

	do
	{
		//
		// ============================================================
		// Stage 0
		//
		// Gather 8
		// Use    5
		// Save   3
		// ============================================================
		//

		const __m256i indices32_stage0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage0 = _mm512_cvtepu32_epi64(indices32_stage0);
		const __m512i bottomIndices64_stage0 = _mm512_add_epi64(indices64_stage0, _mm512_set1_epi64(widthPixels));

		const __m512i gatherTop0 = _mm512_i64gather_epi64(indices64_stage0, readBase, 4);
		const __m512i gatherBottom0 = _mm512_i64gather_epi64(bottomIndices64_stage0, readBase, 4);

		pTransition += 8;

		//
		// PP0 PP1 PP2 PP3 PP4
		//
		Process5PackedPairs_UNIQUE_INDEX_MASKED_ZEROS(gatherTop0, gatherBottom0, pWrite);

		//
		// Save:
		// PP5 PP6 PP7
		//
		carryTop = gatherTop0;
		carryBottom = gatherBottom0;


		//
		// ============================================================
		// Stage 1
		//
		// Saved 3 + Gathered 2
		// Use    5
		// Save   6
		// ============================================================
		//

		const __m256i indices32_stage1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage1 = _mm512_cvtepu32_epi64(indices32_stage1);
		const __m512i bottomIndices64_stage1 = _mm512_add_epi64(indices64_stage1, _mm512_set1_epi64(widthPixels));
		const __m512i gatherTop1 = _mm512_i64gather_epi64(indices64_stage1, readBase, 4);
		const __m512i gatherBottom1 = _mm512_i64gather_epi64(bottomIndices64_stage1, readBase, 4);

		pTransition += 7;

		//
		// Build:
		//
		// PP5 PP6 PP7 PP8 PP9
		//
		const __m512i workingTop1 = _mm512_permutex2var_epi64(carryTop, stage1Indices, gatherTop1);
		const __m512i workingBottom1 = _mm512_permutex2var_epi64(carryBottom, stage1Indices, gatherBottom1);

		Process5PackedPairs_UNIQUE_INDEX_MASKED_ZEROS(workingTop1, workingBottom1, pWrite);

		//
		// Save gatherTop1/gatherBottom1
		// for Stage 2.
		//
		carryTop = gatherTop1;
		carryBottom = gatherBottom1;


		//
		// ============================================================
		// Stage 2
		//
		// Use    PP10 PP11 PP12 PP13 PP14
		// Discard PP15
		// ============================================================
		//
		// Assumes gatherTop1 contained:
		//
		// PP8 PP9 PP10 PP11 PP12 PP13 PP14 PP15
		//
		// Need:
		//
		// PP10 PP11 PP12 PP13 PP14
		//

		const __m512i stage2Indices =
			_mm512_set_epi64(
				0, 0, 0,
				6, 5, 4, 3, 2);

		const __m512i workingTop2 = _mm512_permutexvar_epi64(stage2Indices, carryTop);
		const __m512i workingBottom2 = _mm512_permutexvar_epi64(stage2Indices, carryBottom);

		Process5PackedPairs_UNIQUE_INDEX_MASKED_ZEROS(workingTop2, workingBottom2, pWrite);
	} while (pWrite + 14 < pWriteEnd);

	dword_t destPixelOffset = bufferLength - (bufferLength % 15);
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Exp206c : Test to determine if the cause of teh high-variance is reusing the same INDEX value MANY times in the same Bytewise-Permute
void BitCanvas32::DoDelta_AVX512_experiment206c(const PIXELMAP* lpTransitionTable)
{
	const PIXELMAP* pTransition = lpTransitionTable;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength - 0;

	//
	// Carries are stored as raw PackedPairs.
	//
	__m512i carryTop;
	__m512i carryBottom;

	//
	// lane indices used with _mm512_permutex2var_epi64()
	//
	const __m512i stage1Indices =
		_mm512_set_epi64(
			0, 0, 0,
			9, 8,      // gather PP9 PP8
			7, 6, 5    // carry PP7 PP6 PP5
		);

	do
	{
		//
		// ============================================================
		// Stage 0
		//
		// Gather 8
		// Use    5
		// Save   3
		// ============================================================
		//

		const __m256i indices32_stage0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage0 = _mm512_cvtepu32_epi64(indices32_stage0);
		const __m512i bottomIndices64_stage0 = _mm512_add_epi64(indices64_stage0, _mm512_set1_epi64(widthPixels));

		const __m512i gatherTop0 = _mm512_i64gather_epi64(indices64_stage0, readBase, 4);
		const __m512i gatherBottom0 = _mm512_i64gather_epi64(bottomIndices64_stage0, readBase, 4);

		pTransition += 8;

		//
		// PP0 PP1 PP2 PP3 PP4
		//
		Process5PackedPairs_DUPLICATED_ZERO_INDEX(gatherTop0, gatherBottom0, pWrite);

		//
		// Save:
		// PP5 PP6 PP7
		//
		carryTop = gatherTop0;
		carryBottom = gatherBottom0;


		//
		// ============================================================
		// Stage 1
		//
		// Saved 3 + Gathered 2
		// Use    5
		// Save   6
		// ============================================================
		//

		const __m256i indices32_stage1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage1 = _mm512_cvtepu32_epi64(indices32_stage1);
		const __m512i bottomIndices64_stage1 = _mm512_add_epi64(indices64_stage1, _mm512_set1_epi64(widthPixels));
		const __m512i gatherTop1 = _mm512_i64gather_epi64(indices64_stage1, readBase, 4);
		const __m512i gatherBottom1 = _mm512_i64gather_epi64(bottomIndices64_stage1, readBase, 4);

		pTransition += 7;

		//
		// Build:
		//
		// PP5 PP6 PP7 PP8 PP9
		//
		const __m512i workingTop1 = _mm512_permutex2var_epi64(carryTop, stage1Indices, gatherTop1);
		const __m512i workingBottom1 = _mm512_permutex2var_epi64(carryBottom, stage1Indices, gatherBottom1);

		Process5PackedPairs_DUPLICATED_ZERO_INDEX(workingTop1, workingBottom1, pWrite);

		//
		// Save gatherTop1/gatherBottom1
		// for Stage 2.
		//
		carryTop = gatherTop1;
		carryBottom = gatherBottom1;


		//
		// ============================================================
		// Stage 2
		//
		// Use    PP10 PP11 PP12 PP13 PP14
		// Discard PP15
		// ============================================================
		//
		// Assumes gatherTop1 contained:
		//
		// PP8 PP9 PP10 PP11 PP12 PP13 PP14 PP15
		//
		// Need:
		//
		// PP10 PP11 PP12 PP13 PP14
		//

		const __m512i stage2Indices =
			_mm512_set_epi64(
				0, 0, 0,
				6, 5, 4, 3, 2);

		const __m512i workingTop2 = _mm512_permutexvar_epi64(stage2Indices, carryTop);
		const __m512i workingBottom2 = _mm512_permutexvar_epi64(stage2Indices, carryBottom);

		Process5PackedPairs_DUPLICATED_ZERO_INDEX(workingTop2, workingBottom2, pWrite);
	} while (pWrite + 14 < pWriteEnd);

	dword_t destPixelOffset = bufferLength - (bufferLength % 15);
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}


__forceinline void Process4PackedPairs(__m512i pixels_12, __m512i pixels_34, dword_t*& pWrite)
{
	const __m512i decay63 = _mm512_set1_epi16(63);
	const __m512i zero512 = _mm512_set1_epi16(0);
	const __m256i zero = _mm256_setzero_si256();

	//
	// Split the gathered data into two 128-bit halves.
	//
	const __m256i topLo128 = _mm512_castsi512_si256(pixels_12);

	const __m256i bottomLo128 = _mm512_castsi512_si256(pixels_34);

	//
	// Process first two PackedPairs.
	//
	__m512i resultLo = _mm512_add_epi16(
		_mm512_cvtepu8_epi16(topLo128),
		_mm512_cvtepu8_epi16(bottomLo128)); /* sum pixel rows (1+3, and 2+4) */

	resultLo = _mm512_add_epi16(resultLo, _mm512_bsrli_epi128(resultLo, 8)); /* sum the 2 sums */
	resultLo = _mm512_mullo_epi16(resultLo, decay63);
	resultLo = _mm512_srli_epi16(resultLo, DECAY_SHIFT + 2);

	//
	// Permute so the valid pixels occupy
	// the first 256bits of each register.
	//
	const __m512i permuteIndices = _mm512_setr_epi64(0, 2, 4, 6, 1, 3, 5, 7);
	const __m512i resultLoPermuted = _mm512_permutexvar_epi64(permuteIndices, resultLo);

	const __m256i resultLo16 = _mm512_castsi512_si256(resultLoPermuted);

	__m256i result8 = _mm256_packus_epi16(resultLo16, zero); /* pack the average back into 32bit pixel format */

	// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
	//
	// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
	__m256i resultPermuted = _mm256_permute4x64_epi64(result8, _MM_SHUFFLE(3, 1, 2, 0));
	__m128i finalPixels = _mm256_castsi256_si128(resultPermuted);

	//
	// Four output pixels.
	//
	//memcpy(pWrite, &finalPixels, 16);
	_mm_storeu_si128(reinterpret_cast<__m128i*>(pWrite), finalPixels);
	pWrite += 4;
}

//Stage0: Gather 8, use 4, save 4.
//Stage1: Gather 0, use 4.
//REPEAT. (8 pixel cycle)

/** Exp207a
    @brief AVX512 PackedPair SlidingWindow2StageVariant

    Reuse excess PackedPairs across
    iterations to increase Gather
    utilization.

    Gather utilization improves to 100% using a repeating 2-stage cycle.
*/
void BitCanvas32::DoDelta_AVX512_experiment207a(const PIXELMAP* lpTransitionTable)
{
	const PIXELMAP* pTransition = lpTransitionTable;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength - 0;

	//
	// Carries are stored as raw PackedPairs.
	//
	__m512i carryTop;
	__m512i carryBottom;

	do
	{
		//
		// ============================================================
		// Stage 0
		//
		// Gather 8
		// Use    5
		// Save   3
		// ============================================================
		//

		const __m256i indices32_stage0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage0 = _mm512_cvtepu32_epi64(indices32_stage0);
		const __m512i bottomIndices64_stage0 = _mm512_add_epi64(indices64_stage0, _mm512_set1_epi64(widthPixels));

		const __m512i gatherTop0 = _mm512_i64gather_epi64(indices64_stage0, readBase, 4);
		const __m512i gatherBottom0 = _mm512_i64gather_epi64(bottomIndices64_stage0, readBase, 4);

		pTransition += 8;

		//
		// PP0 PP1 PP2 PP3
		//
		Process4PackedPairs(gatherTop0, gatherBottom0, pWrite);

		//
		// Save:
		// PP4 PP5 PP6 PP7
		//
		carryTop = gatherTop0;
		carryBottom = gatherBottom0;

		//
		// ============================================================
		// Stage 1
		//
		// Saved 4
		// Use   4
		// ============================================================
		//

		//
		// Build:
		//
		// PP4 PP5 PP6 PP7
		//
		const __m512i stage1Indices =
			_mm512_set_epi64(
				0, 0, 0, 0,
				7, 6, 5, 4); // carry PP7 PP6 PP5 PP4

		// TODO: JRDV: FUTURE: could simply bytewise permute directly into the Arithmetic form
		const __m512i workingTop1 = _mm512_permutexvar_epi64(stage1Indices, carryTop);
		const __m512i workingBottom1 = _mm512_permutexvar_epi64(stage1Indices, carryBottom);

		Process4PackedPairs(workingTop1, workingBottom1, pWrite);
	} while (pWrite + 7 < pWriteEnd);

	dword_t destPixelOffset = bufferLength - (bufferLength % 8);
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Exp207b: Widen DoDelta_AVX2_experiment204b
void BitCanvas32::DoDelta_AVX512_experiment207b(const PIXELMAP* lpTransitionTable)
{
	const __m512i decay63 = _mm512_set1_epi16(63);
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;
	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength;

	do
	{
		//
		// Gather eight PackedPairs.
		//
		const __m256i pixel1Indices32 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(lpTransitionTable));

		lpTransitionTable += 8;

		const __m512i pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);
		const __m512i pixel3Indices64 = _mm512_add_epi64(pixel1Indices64, _mm512_set1_epi64(widthPixels)); // _mm_set1_epi64x()???

		const __m512i pixels_12_raw = _mm512_i64gather_epi64(pixel1Indices64, reinterpret_cast<const long long*>(readBase), 4);
		const __m512i pixels_34_raw = _mm512_i64gather_epi64(pixel3Indices64, reinterpret_cast<const long long*>(readBase), 4);

		//
		// Split the gathered data into two 128-bit halves.
		//
		const __m256i topLo128 = _mm512_castsi512_si256(pixels_12_raw);
		const __m256i topHi128 = _mm512_extracti64x4_epi64(pixels_12_raw, 1);

		const __m256i bottomLo128 = _mm512_castsi512_si256(pixels_34_raw);
		const __m256i bottomHi128 = _mm512_extracti64x4_epi64(pixels_34_raw, 1);

		//
		// Process first two PackedPairs.
		//
		__m512i resultLo = _mm512_add_epi16(
			_mm512_cvtepu8_epi16(topLo128),
			_mm512_cvtepu8_epi16(bottomLo128)); /* sum pixel rows (1+3, and 2+4) */

		resultLo = _mm512_add_epi16(resultLo, _mm512_bsrli_epi128(resultLo, 8)); /* sum the 2 sums */
		resultLo = _mm512_mullo_epi16(resultLo, decay63);
		resultLo = _mm512_srli_epi16(resultLo, DECAY_SHIFT + 2);

		//
		// Process second two PackedPairs.
		//
		__m512i resultHi = _mm512_add_epi16(
			_mm512_cvtepu8_epi16(topHi128),
			_mm512_cvtepu8_epi16(bottomHi128)); /* sum pixel rows (1+3, and 2+4) */

		resultHi = _mm512_add_epi16(resultHi, _mm512_bsrli_epi128(resultHi, 8)); /* sum the 2 sums */
		resultHi = _mm512_mullo_epi16(resultHi, decay63);
		resultHi = _mm512_srli_epi16(resultHi, DECAY_SHIFT + 2);

		//
		// Permute so the valid pixels occupy
		// the first 256bits of each register.
		//
		const __m512i permuteIndices = _mm512_setr_epi64(0, 2, 4, 6, 1, 3, 5, 7);
		const __m512i resultLoPermuted = _mm512_permutexvar_epi64(permuteIndices, resultLo);
		const __m512i resultHiPermuted = _mm512_permutexvar_epi64(permuteIndices, resultHi);

		const __m256i resultLo16 = _mm512_castsi512_si256(resultLoPermuted);
		const __m256i resultHi16 = _mm512_castsi512_si256(resultHiPermuted);

		const __m256i result8 = _mm256_packus_epi16(resultLo16, resultHi16); /* pack the average back into 32bit pixel format */

		// result = {A, B, C, D, A, B, C, D, E, F, G, H, E, F, G, H}
		//
		// permute to {A, B, C, D, E, F, G, H, A, B, C, D, E, F, G, H}
		__m256i resultPermuted = _mm256_permute4x64_epi64(result8, _MM_SHUFFLE(3, 1, 2, 0));

		// Write EIGHT output pixels.
		_mm256_storeu_si256(reinterpret_cast<__m256i*>(pWrite), resultPermuted);

		pWrite += 8;

	} while (pWrite + 7 < pWriteEnd);
}



//Stage0: Gather 8, use 5, save 3.
//Stage1: Gather 8, use 2+3, save 6.
//Stage2: Gather 0, use 5, save 1.
//Stage3: Gather 8, use 4+1, save 4.
//Stage4: Gather 8, use 1+4, save 7.
//Stage5: Gather 0, use 5, save 2.
//Stage6: Gather 8, use 3+2 save 5.
//Stage7: Gather 0, use 5.
//REPEAT. (40 pixel cycle)

/** @brief AVX512 PackedPair SlidingWindow8StageVariant

    Reuse excess PackedPairs across
    iterations to increase Gather
    utilization.

    Gather utilization improves from:

        93.75%

    to:

        100%

    using a repeating 8-stage cycle.
*/
void BitCanvas32::DoDelta_AVX512_experiment208a(const PIXELMAP* lpTransitionTable)
{
	const PIXELMAP* pTransition = lpTransitionTable;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* pWrite = m_pWriteBuffer32;
	dword_t* pWriteEnd = pWrite + bufferLength - 0;

	//if (bufferLength % 15 != 0)
	//{
	//	throw new std::exception("foo");
	//}

	//
	// Carries are stored as raw PackedPairs.
	//
	__m512i carryTop;
	__m512i carryBottom;

	//
	// lane indices used with _mm512_permutex2var_epi64()
	//
	const __m512i stage1Indices =
		_mm512_set_epi64(
			0, 0, 0,
			9, 8,      // gather PP9 PP8
			7, 6, 5    // carry PP7 PP6 PP5
		);

	do
	{
		//
		// ============================================================
		// Stage 0
		//
		// Gather 8
		// Use    5
		// Save   3
		// ============================================================
		//

		const __m256i indices32_stage0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage0 = _mm512_cvtepu32_epi64(indices32_stage0);
		const __m512i bottomIndices64_stage0 = _mm512_add_epi64(indices64_stage0, _mm512_set1_epi64(widthPixels));

		const __m512i gatherTop0 = _mm512_i64gather_epi64(indices64_stage0, readBase, 4);
		const __m512i gatherBottom0 = _mm512_i64gather_epi64(bottomIndices64_stage0, readBase, 4);

		pTransition += 8;

		//
		// PP0 PP1 PP2 PP3 PP4
		//
		Process5PackedPairs(gatherTop0, gatherBottom0, pWrite);

		//
		// Save:
		// PP5 PP6 PP7
		//
		carryTop = gatherTop0;
		carryBottom = gatherBottom0;


		//
		// ============================================================
		// Stage 1
		//
		// Saved 3 + Gathered 2
		// Use    5
		// Save   6
		// ============================================================
		//

		const __m256i indices32_stage1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage1 = _mm512_cvtepu32_epi64(indices32_stage1);
		const __m512i bottomIndices64_stage1 = _mm512_add_epi64(indices64_stage1, _mm512_set1_epi64(widthPixels));
		const __m512i gatherTop1 = _mm512_i64gather_epi64(indices64_stage1, readBase, 4);
		const __m512i gatherBottom1 = _mm512_i64gather_epi64(bottomIndices64_stage1, readBase, 4);

		pTransition += 8;

		//
		// Build:
		//
		// PP5 PP6 PP7 PP8 PP9
		//
		const __m512i workingTop1 = _mm512_permutex2var_epi64(carryTop, stage1Indices, gatherTop1);
		const __m512i workingBottom1 = _mm512_permutex2var_epi64(carryBottom, stage1Indices, gatherBottom1);

		Process5PackedPairs(workingTop1, workingBottom1, pWrite);

		//
		// Save gatherTop1/gatherBottom1
		// for Stage 2.
		//
		carryTop = gatherTop1;
		carryBottom = gatherBottom1;


		//
		// ============================================================
		// Stage 2
		//
		// Use    PP10 PP11 PP12 PP13 PP14
		// Save   PP15
		// ============================================================
		//
		// Assumes gatherTop1 contained:
		//
		// PP8 PP9 PP10 PP11 PP12 PP13 PP14 PP15
		//
		// Need:
		//
		// PP10 PP11 PP12 PP13 PP14
		//

		const __m512i stage2Indices =
			_mm512_set_epi64(
				0, 0, 0,
				6, 5, 4, 3, 2); // PP14 PP13 PP12 PP11 PP10

		const __m512i workingTop2 = _mm512_permutexvar_epi64(stage2Indices, carryTop);
		const __m512i workingBottom2 = _mm512_permutexvar_epi64(stage2Indices, carryBottom);

		Process5PackedPairs(workingTop2, workingBottom2, pWrite);


		//
		// ============================================================
		// Stage 3
		//
		// Saved 1 + Gathered 4
		// Use    5
		// Save   4
		// ============================================================
		//
		const __m512i stage3Indices =
			_mm512_set_epi64(
				0, 0, 0,
				11, 10, 9, 8, // gather PP19 PP18 PP17 PP16
				7             // carry PP15
			);

		const __m256i indices32_stage3 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage3 = _mm512_cvtepu32_epi64(indices32_stage3);
		const __m512i bottomIndices64_stage3 = _mm512_add_epi64(indices64_stage3, _mm512_set1_epi64(widthPixels));
		const __m512i gatherTop3 = _mm512_i64gather_epi64(indices64_stage3, readBase, 4);
		const __m512i gatherBottom3 = _mm512_i64gather_epi64(bottomIndices64_stage3, readBase, 4);

		pTransition += 8;

		//
		// Build:
		//
		// PP15 PP16 PP17 PP18 PP19
		//
		const __m512i workingTop3 = _mm512_permutex2var_epi64(carryTop, stage3Indices, gatherTop3);
		const __m512i workingBottom3 = _mm512_permutex2var_epi64(carryBottom, stage3Indices, gatherBottom3);

		Process5PackedPairs(workingTop3, workingBottom3, pWrite);

		//
		// Save gatherTop3/gatherBottom3
		// for Stage 4.
		//
		carryTop = gatherTop3;
		carryBottom = gatherBottom3;


		//
		// ============================================================
		// Stage 4
		//
		// Saved 4 + Gathered 1
		// Use    5
		// Save   7
		// ============================================================
		//
		const __m512i stage4Indices =
			_mm512_set_epi64(
				0, 0, 0,
				8,          // gather PP24
				7, 6, 5, 4  // carry PP23 PP22 PP21 PP20
			);

		const __m256i indices32_stage4 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage4 = _mm512_cvtepu32_epi64(indices32_stage4);
		const __m512i bottomIndices64_stage4 = _mm512_add_epi64(indices64_stage4, _mm512_set1_epi64(widthPixels));
		const __m512i gatherTop4 = _mm512_i64gather_epi64(indices64_stage4, readBase, 4);
		const __m512i gatherBottom4 = _mm512_i64gather_epi64(bottomIndices64_stage4, readBase, 4);

		pTransition += 8;

		//
		// Build:
		//
		// PP20 PP21 PP22 PP23 PP24
		//
		const __m512i workingTop4 = _mm512_permutex2var_epi64(carryTop, stage4Indices, gatherTop4);
		const __m512i workingBottom4 = _mm512_permutex2var_epi64(carryBottom, stage4Indices, gatherBottom4);

		Process5PackedPairs(workingTop4, workingBottom4, pWrite);

		//
		// Save gatherTop3/gatherBottom3
		// for Stage 5.
		//
		carryTop = gatherTop4;
		carryBottom = gatherBottom4;


		//
		// ============================================================
		// Stage 5
		//
		// Use    PP25 PP26 PP27 PP28 PP29
		// Save   PP30
		// ============================================================
		//
		// Assumes gatherTop4 contained:
		//
		// PP23 PP24 PP25 PP26 PP27 PP28 PP29 PP30
		//
		// Need:
		//
		// PP25 PP26 PP27 PP28 PP29
		//

		const __m512i stage5Indices =
			_mm512_set_epi64(
				0, 0, 0,
				5, 4, 3, 2, 1); // PP29 PP28 PP27 PP26 PP25

		const __m512i workingTop5 = _mm512_permutexvar_epi64(stage5Indices, carryTop);
		const __m512i workingBottom5 = _mm512_permutexvar_epi64(stage5Indices, carryBottom);

		Process5PackedPairs(workingTop5, workingBottom5, pWrite);


		//
		// ============================================================
		// Stage 6
		//
		// Saved 2 + Gathered 3
		// Use    5
		// Save   5
		// ============================================================
		//
		const __m512i stage6Indices =
			_mm512_set_epi64(
				0, 0, 0,
				10, 9, 8, // gather PP34 PP33 PP32
				7, 6      // carry PP31 PP30
			);

		const __m256i indices32_stage6 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));
		const __m512i indices64_stage6 = _mm512_cvtepu32_epi64(indices32_stage6);
		const __m512i bottomIndices64_stage6 = _mm512_add_epi64(indices64_stage6, _mm512_set1_epi64(widthPixels));
		const __m512i gatherTop6 = _mm512_i64gather_epi64(indices64_stage6, readBase, 4);
		const __m512i gatherBottom6 = _mm512_i64gather_epi64(bottomIndices64_stage6, readBase, 4);

		pTransition += 8;

		//
		// Build:
		//
		// PP30 PP31 PP32 PP33 PP34
		//
		const __m512i workingTop6 = _mm512_permutex2var_epi64(carryTop, stage6Indices, gatherTop6);
		const __m512i workingBottom6 = _mm512_permutex2var_epi64(carryBottom, stage6Indices, gatherBottom6);

		Process5PackedPairs(workingTop6, workingBottom6, pWrite);

		//
		// Save gatherTop6/gatherBottom6
		// for Stage 7.
		//
		carryTop = gatherTop6;
		carryBottom = gatherBottom6;

		//
		// ============================================================
		// Stage 7
		//
		// Use    PP35 PP36 PP37 PP38 PP39
		// Save   n/a
		// ============================================================
		//
		// Assumes gatherTop4 contained:
		//
		// PP32 PP33 PP34 PP35 PP36 PP37 PP38 PP39
		//
		// Need:
		//
		// PP35 PP36 PP37 PP38 PP39
		//
		const __m512i stage7Indices =
			_mm512_set_epi64(
				0, 0, 0,
				7, 6, 5, 4, 3); // PP39 PP38 PP37 PP36 PP35

		const __m512i workingTop7 = _mm512_permutexvar_epi64(stage7Indices, carryTop);
		const __m512i workingBottom7 = _mm512_permutexvar_epi64(stage7Indices, carryBottom);

		Process5PackedPairs(workingTop7, workingBottom7, pWrite);
	} while (pWrite + 39 < pWriteEnd);

	dword_t destPixelOffset = bufferLength - (bufferLength % 40);
	Exp200_ScalarTail(lpTransitionTable, destPixelOffset);
}

// Exp209a: Scalar Gather, widen Exp0_Human3
void BitCanvas32::DoDelta_AVX2_experiment209a(const PIXELMAP* lpTransitionTable)
{
	const __m256i m_zero = _mm256_setzero_si256();
	__m256i    pixels_12;
	__m256i    pixels_34;
	__m256i    pixel_sum_13_24;
	__m256i    px12;
	__m256i    px34;
	__m256i    high_bits_sum_13;
	__m256i    low_bits_sum_24;
	__m256i    final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	do
	{
		const dword_t pixel = *pTransition++;
		const dword_t pixel3 = pixel + widthPixels;

		pixels_12 = _mm256_zextsi128_si256(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel]))));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm256_zextsi128_si256(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel3])))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm256_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm256_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm256_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm256_srli_si256(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		//low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits
		low_bits_sum_24 = (pixel_sum_13_24);

		final_pixel = _mm256_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		const __m256i decay_scale = _mm256_set1_epi16(16128); // 16128 = 63 * 256
		final_pixel = _mm256_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm256_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm256_cvtsi256_si32(final_pixel); // take the low 32bits

		const dword_t  pixelB1 = *pTransition++;
		const dword_t  pixelB3 = pixelB1 + widthPixels;

		pixels_12 = _mm256_zextsi128_si256(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB1]))));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm256_zextsi128_si256(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3])))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm256_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm256_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm256_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm256_srli_si256(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = (pixel_sum_13_24);

		final_pixel = _mm256_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		final_pixel = _mm256_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm256_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm256_cvtsi256_si32(final_pixel); // take the low 32bits
	} while (pWrite < pWriteEnd);
}

// Exp209b: Scalar Gather, increase Arithmetic utilization
void BitCanvas32::DoDelta_AVX2_experiment209b(const PIXELMAP* lpTransitionTable)
{
	const __m256i m_zero = _mm256_setzero_si256();
	const __m256i decay_scale = _mm256_set1_epi16(16128); // 16128 = 63 * 256
	__m256i pixels_12;
	__m256i pixels_34;
	__m256i pixel_sum_13_24;
	__m256i px12;
	__m256i px34;
	__m256i high_bits_sum_13;
	__m256i low_bits_sum_24;
	__m256i final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	do
	{
		const dword_t pixelA = *pTransition++;
		const dword_t pixelB = *pTransition++;

		const dword_t pixelA3 = pixelA + widthPixels;
		const dword_t pixelB3 = pixelB + widthPixels;

		//
		// Read four PackedPairs.
		//
		pixels_12 = _mm256_set_epi64x(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA]));

		pixels_34 = _mm256_set_epi64x(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA3]));

		px12 = _mm256_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm256_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm256_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm256_srli_si256(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm256_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm256_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm256_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		__m256i indices = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
		final_pixel = _mm256_permutevar8x32_epi32(final_pixel, indices);
		//
		// Two output pixels.
		//
		_mm_storeu_si64(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(final_pixel));

		pWrite += 2;

	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 2));
}

// Exp209cx3: testing 3 micro-optimizations
// I think this was also another half baked idea about increase Arithmetic utilization again,
// before coming to the concludion of trying Exp204d
// TODO: Exp209cx3, see if we can load this faster/wider (<---- this was the idea!)
// More accurately I have three ideas to test, but I don't want to create 8 experiments, so I'll use conditional compiling and compare each to Exp209b
// TT read: two scalar 32bit reads vs one scalar 64bit read vs SIMD read
// PP read: C++ 64bit PackedPair read vs SIMD PackedPair read
// Pixel unpacking: TWO calls to _mm256_set_epi64x, vs use _mm256_set_epi64x once, and _mm256_unpacklo_epi8/_mm256_unpackhi_epi8
void BitCanvas32::DoDelta_AVX2_experiment209cx3(const PIXELMAP* lpTransitionTable)
{
	const __m256i m_zero = _mm256_setzero_si256();
	const __m256i decay_scale = _mm256_set1_epi16(16128); // 16128 = 63 * 256
	__m256i pixels_12;
	__m256i pixels_34;
	__m256i pixel_sum_13_24;
	__m256i px12;
	__m256i px34;
	__m256i high_bits_sum_13;
	__m256i low_bits_sum_24;
	__m256i final_pixel;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	//dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	// two scalar 32bit reads vs one scalar 64bit read vs SIMD read
	// TWO calls to _mm256_set_epi64x, vs use _mm256_set_epi64x once, and _mm256_unpacklo_epi8/_mm256_unpackhi_epi8
	// C++ 64bit PackedPair read vs SIMD PackedPair read

	//const uint64_t widthPixels2 = uint64_t(widthPixels) + uint64_t(widthPixels) << 32;

	// _mm256_castsi256_si128, _mm256_cvtsi256_si32
	do
	{
#if 1 // one scalar 64bit read
		const uint64_t pixelAB = *reinterpret_cast<const uint64_t*>(pTransition);
		pTransition += 2;
		//const dword_t pixelA = pixelAB & 0xFFFFFFFF;
		//const dword_t pixelB = pixelAB >> 32;

		//const uint64_t pixelAB3 = pixelAB + widthPixels2;
		//const dword_t pixelA3 = pixelAB3 & 0xFFFFFFFF;
		//const dword_t pixelB3 = pixelAB3 >> 32;

		const dword_t pixelA = pixelAB & 0xFFFFFFFF;
		const dword_t pixelB = pixelAB >> 32;

		const dword_t pixelA3 = pixelA + widthPixels;
		const dword_t pixelB3 = pixelB + widthPixels;
#else // two scalar 32bit reads
		const dword_t pixelA = *pTransition++;
		const dword_t pixelB = *pTransition++;

		const dword_t pixelA3 = pixelA + widthPixels;
		const dword_t pixelB3 = pixelB + widthPixels;
#endif
		//
		// Read four PackedPairs.
		//

#if 1 // TWO calls to _mm256_set_epi64x

#if 1 // SIMD PackedPair read
		pixels_12 = _mm256_set_m128i(
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB]))),
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA]))));

		pixels_34 = _mm256_set_m128i(
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3]))),
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA3]))));
#else // C++ 64bit PackedPair read
		pixels_12 = _mm256_set_epi64x(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA]));

		pixels_34 = _mm256_set_epi64x(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA3]));
#endif

		//pixels_34 = _mm256_set_epi64x(1, 3, 5, 7);

		px12 = _mm256_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm256_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */

#else // use _mm256_set_epi64x once, and _mm256_unpacklo_epi8/_mm256_unpackhi_epi8

#if 0 // SIMD PackedPair read
		static_assert(false, "SIMD PackedPair read + _mm256_set_epi64x are difficult to mix");
		pixels_12 = _mm256_set_m128i(
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB]))),
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA]))));

		pixels_34 = _mm256_set_m128i(
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3]))),
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA3]))));
#else // C++ 64bit PackedPair read
		__m256i pixels_1234 = _mm256_set_epi64x(
			*reinterpret_cast<const long long*>(&readBase[pixelB3]),
			*reinterpret_cast<const long long*>(&readBase[pixelB]),
			*reinterpret_cast<const long long*>(&readBase[pixelA3]),
			*reinterpret_cast<const long long*>(&readBase[pixelA]));
#endif

		//pixels_34 = _mm256_set_epi64x(1, 3, 5, 7);

		px12 = _mm256_unpacklo_epi8(pixels_1234, m_zero); /* unpack pixels 12 */
		px34 = _mm256_unpackhi_epi8(pixels_1234, m_zero); /* unpack pixels 34 */
#endif

		pixel_sum_13_24 = _mm256_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		//
		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		//
		high_bits_sum_13 = _mm256_srli_si256(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm256_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm256_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm256_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		//__m256i indices = _mm256_setr_epi32(7, 3, 6, 2, 5, 1, 4, 0);
		__m256i indices = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
		final_pixel = _mm256_permutevar8x32_epi32(final_pixel, indices);
		//
		// Four output pixels.
		//
		//_mm_storeu_si128(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(final_pixel));
		//
		// Two output pixels.
		//
		_mm_storeu_si64(reinterpret_cast<__m128i*>(pWrite), _mm256_castsi256_si128(final_pixel));

		//pWrite += 4;
		pWrite += 2;

	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 2));
}

// Exp210a: Scalar Gather, widen Exp0_Human3
void BitCanvas32::DoDelta_AVX512_experiment210a(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	__m512i    pixels_12;
	__m512i    pixels_34;
	__m512i    pixel_sum_13_24;
	__m512i    px12;
	__m512i    px34;
	__m512i    high_bits_sum_13;
	__m512i    low_bits_sum_24;
	__m512i    final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 2);

	do
	{
		const dword_t pixel = *pTransition++;
		const dword_t pixel3 = pixel + widthPixels;

		pixels_12 = _mm512_zextsi128_si512(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel]))));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm512_zextsi128_si512(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixel3])))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm512_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm512_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm512_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm512_bsrli_epi128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		//low_bits_sum_24 = _mm_move_epi64(pixel_sum_13_24); // take the low 64bits
		low_bits_sum_24 = (pixel_sum_13_24);

		final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm512_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm512_cvtsi512_si32(final_pixel); // take the low 32bits

		const dword_t  pixelB1 = *pTransition++;
		const dword_t  pixelB3 = pixelB1 + widthPixels;

		pixels_12 = _mm512_zextsi128_si512(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB1]))));  /* read in pixels 1 & 2 using a single memory read operation */
		pixels_34 = _mm512_zextsi128_si512(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3])))); /* read in pixels 3 & 4 using a single memory read operation */

		px12 = _mm512_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm512_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm512_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm512_bsrli_epi128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = (pixel_sum_13_24);

		final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		// The basic idea is that "decay" is to take 63/64 of the final value of the pixel.
		// Since we already added 4 pixels, we *also* need to divide by 4 as well.
		// We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time.
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm512_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		*pWrite++ = _mm512_cvtsi512_si32(final_pixel); // take the low 32bits
	} while (pWrite < pWriteEnd);
}

// Exp210b: Scalar Gather, widen Exp0_Human3
void BitCanvas32::DoDelta_AVX512_experiment210b(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	__m512i    pixels_12;
	__m512i    pixels_34;
	__m512i    pixel_sum_13_24;
	__m512i    px12;
	__m512i    px34;
	__m512i    high_bits_sum_13;
	__m512i    low_bits_sum_24;
	__m512i    final_pixel;
	const dword_t* readBase = m_pReadBuffer32;
	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;
	dword_t* pWrite = writeBase;
	const   dword_t    widthPixels = m_dwBufferWidth;
	const dword_t    bufferLength = m_dwBufferWidth * m_dwBufferHeight;
	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	do
	{
		const dword_t pixelA1 = *pTransition++;
		const dword_t pixelB1 = *pTransition++;
		const dword_t pixelC1 = *pTransition++;
		const dword_t pixelD1 = *pTransition++;
		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;
		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;

		//
		// Read eight PackedPairs.
		//
		pixels_12 = _mm512_set_epi64(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelD1]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelC1]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB1]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA1]));

		pixels_34 = _mm512_set_epi64(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelD3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelC3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA3]));

		px12 = _mm512_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm512_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */
		pixel_sum_13_24 = _mm512_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		high_bits_sum_13 = _mm512_bsrli_epi128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm512_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		const __m512i indices = _mm512_setr_epi32(0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15);
		final_pixel = _mm512_permutexvar_epi32(indices, final_pixel);
		//
		// Four output pixels.
		//
		_mm_storeu_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(final_pixel));

		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp210cx3: testing 3 micro-optimizations
// The logical parallel to Exp209cx3
// I have three ideas to test, but I don't want to create 8 experiments, so I'll use conditional compiling and compare each to Exp210b
// TT read: two scalar 32bit reads vs one scalar 64bit read vs SIMD read
// PP read: C++ 64bit PackedPair read vs SIMD PackedPair read
// Pixel unpacking: TWO calls to _mm256_set_epi64x, vs use _mm256_set_epi64x once, and _mm256_unpacklo_epi8/_mm256_unpackhi_epi8
void BitCanvas32::DoDelta_AVX512_experiment210cx3(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256
	__m512i pixels_12;
	__m512i pixels_34;
	__m512i pixel_sum_13_24;
	__m512i px12;
	__m512i px34;
	__m512i high_bits_sum_13;
	__m512i low_bits_sum_24;
	__m512i final_pixel;

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	// two scalar 32bit reads vs one scalar 64bit read vs SIMD read
	// TWO calls to _mm256_set_epi64x, vs use _mm256_set_epi64x once, and _mm256_unpacklo_epi8/_mm256_unpackhi_epi8
	// C++ 64bit PackedPair read vs SIMD PackedPair read

	//const uint64_t widthPixels2 = uint64_t(widthPixels) + uint64_t(widthPixels) << 32;

	// _mm256_castsi256_si128, _mm256_cvtsi256_si32
	do
	{
#if 0 // two scalar 64bit reads
		const uint64_t pixelAB = *reinterpret_cast<const uint64_t*>(pTransition);
		pTransition += 2;
		const uint64_t pixelCD = *reinterpret_cast<const uint64_t*>(pTransition);
		pTransition += 2;
		//const dword_t pixelA = pixelAB & 0xFFFFFFFF;
		//const dword_t pixelB = pixelAB >> 32;

		//const uint64_t pixelAB3 = pixelAB + widthPixels2;
		//const dword_t pixelA3 = pixelAB3 & 0xFFFFFFFF;
		//const dword_t pixelB3 = pixelAB3 >> 32;

		const dword_t pixelA1 = pixelAB & 0xFFFFFFFF;
		const dword_t pixelB1 = pixelAB >> 32;

		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;

		const dword_t pixelC1 = pixelCD & 0xFFFFFFFF;
		const dword_t pixelD1 = pixelCD >> 32;

		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;

#elif 1 // four scalar 32bit reads (LEADING WINNER)
		const dword_t pixelA1 = *pTransition++;
		const dword_t pixelB1 = *pTransition++;
		const dword_t pixelC1 = *pTransition++;
		const dword_t pixelD1 = *pTransition++;
		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;
		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;
#elif 0 // one 128bit SIMD read
		//
		//_mm512_loadu_epi64
		// _mm512_mask_loadu_epi64
		// _mm256_mask_loadu_epi64
		// loads selected 64-bit lanes from p into a 256-bit vector.
		// For each of its four lanes, the corresponding bit in k
		// controls the load: set means load from memory;
		// clear means keep that lane from src.
		// The load is unaligned. It requires AVX-512VL.
		//
		// _mm512_extracti64x2_epi64 / _mm512_mask_extracti64x2_epi64 / _mm512_maskz_extracti64x2_epi64
		//_mm512_loadu_epi64(reinterpret_cast<const __m128i*>(pTransition));
		//_mm512_load_si512(reinterpret_cast<const __m128i*>(pTransition));
		const __m128i pixelABCD1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pTransition));
		const __m128i pixelABCD3 = _mm_add_epi32(pixelABCD1, _mm_set1_epi32(widthPixels));
		pTransition += 4;
		// ~sigh~ extract seems to be bad, not pathologically bad, but 50% worse bad.
		// Either leave in SCALAR land, or stay in SIMD land. Mixing slows.
		const dword_t pixelA1 = _mm_extract_epi32(pixelABCD1, 0);
		const dword_t pixelB1 = _mm_extract_epi32(pixelABCD1, 1);
		const dword_t pixelC1 = _mm_extract_epi32(pixelABCD1, 2);
		const dword_t pixelD1 = _mm_extract_epi32(pixelABCD1, 3);
		const dword_t pixelA3 = _mm_extract_epi32(pixelABCD3, 0);
		const dword_t pixelB3 = _mm_extract_epi32(pixelABCD3, 1);
		const dword_t pixelC3 = _mm_extract_epi32(pixelABCD3, 2);
		const dword_t pixelD3 = _mm_extract_epi32(pixelABCD3, 3);
#endif
		//
		// Read eight PackedPairs.
		//

#if 1 // TWO calls to _mm256_set_epi64x (LEADING WINNER)

#if 1 // SIMD PackedPair read (LEADING WINNER)
		//__m256i lo = _mm256_set_m128i(lane1, lane0);
		//__m256i hi = _mm256_set_m128i(lane3, lane2);

		//pixels_12 = _mm512_inserti64x4(_mm512_zextsi256_si512(lo), hi, 1);
		pixels_12 = _mm512_inserti64x4(_mm512_zextsi256_si512(
			_mm256_set_m128i(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB1]))),
				_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA1]))))),
			_mm256_set_m128i(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelD1]))),
				_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelC1])))), 1);

		//pixels_12 = _mm512_set_m128i(
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelD1]))),
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelC1]))),
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB1]))),
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA1]))));

		pixels_34 = _mm512_inserti64x4(_mm512_zextsi256_si512(
			_mm256_set_m128i(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3]))),
				_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA3]))))),
			_mm256_set_m128i(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelD3]))),
				_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelC3])))), 1);
		//pixels_34 = _mm512_set_m128i(
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelD3]))),
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelC3]))),
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3]))),
		//	_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA3]))));
#else // C++ 64bit PackedPair read
		pixels_12 = _mm512_set_epi64(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelD1]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelC1]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB1]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA1]));

		pixels_34 = _mm512_set_epi64(
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelD3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelC3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelB3]),
			0,
			*reinterpret_cast<const long long*>(&readBase[pixelA3]));
#endif

		//pixels_34 = _mm256_set_epi64x(1, 3, 5, 7);

		px12 = _mm512_unpacklo_epi8(pixels_12, m_zero); /* unpack pixels 12 */
		px34 = _mm512_unpacklo_epi8(pixels_34, m_zero); /* unpack pixels 34 */

#else // use _mm256_set_epi64x once, and _mm256_unpacklo_epi8/_mm256_unpackhi_epi8

#if 0 // SIMD PackedPair read
		static_assert(false, "SIMD PackedPair read + _mm256_set_epi64x are difficult to mix");
		pixels_12 = _mm256_set_m128i(
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB]))),
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA]))));

		pixels_34 = _mm256_set_m128i(
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelB3]))),
			_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&(readBase[pixelA3]))));
#else // C++ 64bit PackedPair read
		__m512i pixels_1234 = _mm512_set_epi64(
			*reinterpret_cast<const long long*>(&readBase[pixelD3]),
			*reinterpret_cast<const long long*>(&readBase[pixelD1]),
			*reinterpret_cast<const long long*>(&readBase[pixelC3]),
			*reinterpret_cast<const long long*>(&readBase[pixelC1]),
			*reinterpret_cast<const long long*>(&readBase[pixelB3]),
			*reinterpret_cast<const long long*>(&readBase[pixelB1]),
			*reinterpret_cast<const long long*>(&readBase[pixelA3]),
			*reinterpret_cast<const long long*>(&readBase[pixelA1]));
#endif

		//pixels_34 = _mm256_set_epi64x(1, 3, 5, 7);

		px12 = _mm512_unpacklo_epi8(pixels_1234, m_zero); /* unpack pixels 12 */
		px34 = _mm512_unpackhi_epi8(pixels_1234, m_zero); /* unpack pixels 34 */
#endif

		pixel_sum_13_24 = _mm512_add_epi16(px12, px34); /* sum pixel rows (1+3, and 2+4) */

		//
		// Now we need to sum the high/low 64bits of the 128bit pixel_sum_13_24
		// More accurate to sum BEFORE decay step
		//
		high_bits_sum_13 = _mm512_bsrli_epi128(pixel_sum_13_24, 8); // take the high 64bits (shift right 8 bytes)
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		final_pixel = _mm512_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		__m512i indices = _mm512_setr_epi32(0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15);
		final_pixel = _mm512_permutexvar_epi32(indices, final_pixel);
		//
		// Four output pixels.
		//
		_mm_storeu_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(final_pixel));

		pWrite += 4;

	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp210d: Scalar Gather (winners from Exp210cx3) + Bytewise Permute
// The reason I like Bytewise-Permute next is that it finally tests something AVX512 can do that AVX2 fundamentally cannot.
void BitCanvas32::DoDelta_AVX512_experiment210d(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 5);

	//0..63     = sourceA bytes
	//64..127   = sourceB bytes
	const __m512i permuteIndices2 =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 68, 3, 64, 3, 69, 3, 65, 3, 70, 3, 66, // P9-P8
			3, 0x34, 3, 0x30, 3, 0x35, 3, 0x31, 3, 0x36, 3, 0x32, // P7-P6
			3, 0x24, 3, 0x20, 3, 0x25, 3, 0x21, 3, 0x26, 3, 0x22, // P5-P4
			3, 0x14, 3, 0x10, 3, 0x15, 3, 0x11, 3, 0x16, 3, 0x12, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	do
	{
// five scalar 32bit reads
		const dword_t pixelA1 = *pTransition++;
		const dword_t pixelB1 = *pTransition++;
		const dword_t pixelC1 = *pTransition++;
		const dword_t pixelD1 = *pTransition++;
		const dword_t pixelE1 = *pTransition++;
		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;
		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;
		const dword_t pixelE3 = pixelE1 + widthPixels;

		//
		// Read ten PackedPairs.
		//

// TWO calls to _mm256_set_epi64x

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD12 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB1])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA1])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD1])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC1]))),
				1);

		//
		// Fifth PackedPair
		//
		const __m128i pixelE12 =
			_mm_loadl_epi64(
				reinterpret_cast<const __m128i*>(&readBase[pixelE1]));

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD34 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB3])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA3])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD3])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC3]))),
				1);

		//
		// Fifth PackedPair
		//
		const __m128i pixelE34 =
			_mm_loadl_epi64(
				reinterpret_cast<const __m128i*>(&readBase[pixelE3]));

		//
		// Convert directly to Arithmetic lanes.
		//
		const __m512i pixels_12_unpacked = _mm512_permutex2var_epi8(pixelsABCD12, permuteIndices2, _mm512_zextsi128_si512(pixelE12)); /* unpack pixels 12 */
		const __m512i pixels_34_unpacked = _mm512_permutex2var_epi8(pixelsABCD34, permuteIndices2, _mm512_zextsi128_si512(pixelE34)); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		const __m512i ones = _mm512_set1_epi16(1);
		__m512i final_pixel = _mm512_madd_epi16(pixel_sum_13_24, ones);

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		//final_pixel = _mm512_mullo_epi16(final_pixel, decay63);
		//final_pixel = _mm512_srli_epi16(final_pixel, DECAY_SHIFT + 2);
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Five output pixels.
		//
		memcpy(pWrite, &result8, 20);
		pWrite += 5;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 5));
}

// Exp210e: Scalar Gather (winners from Exp210cx3) + Bytewise Permute + MADD
// The reason I like Bytewise-Permute next is that it finally tests something AVX512 can do that AVX2 fundamentally cannot.
void BitCanvas32::DoDelta_AVX512_experiment210e(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	//0..63     = sourceA bytes
	//64..127   = sourceB bytes
	const __m512i permuteIndices2 =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 8, 3, 4, 3, 9, 3, 5, 3, 0, 3, 6, // P9-P8
			3, 0x34, 3, 0x30, 3, 0x35, 3, 0x31, 3, 0x36, 3, 0x32, // P7-P6
			3, 0x24, 3, 0x20, 3, 0x25, 3, 0x21, 3, 0x26, 3, 0x22, // P5-P4
			3, 0x14, 3, 0x10, 3, 0x15, 3, 0x11, 3, 0x16, 3, 0x12, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	do
	{

// four scalar 32bit reads (LEADING WINNER)
		const dword_t pixelA1 = *pTransition++;
		const dword_t pixelB1 = *pTransition++;
		const dword_t pixelC1 = *pTransition++;
		const dword_t pixelD1 = *pTransition++;
		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;
		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;

		//
		// Read eight PackedPairs.
		//

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD12 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB1])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA1])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD1])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC1]))),
				1);

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD34 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB3])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA3])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD3])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC3]))),
				1);

		//
		// Convert directly to Arithmetic lanes.
		//
		const __m512i pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices2, pixelsABCD12); /* unpack pixels 12 */
		const __m512i pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices2, pixelsABCD34); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		const __m512i ones = _mm512_set1_epi16(1);
		__m512i final_pixel = _mm512_madd_epi16(pixel_sum_13_24, ones);

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		//final_pixel = _mm512_mullo_epi16(final_pixel, decay63);
		//final_pixel = _mm512_srli_epi16(final_pixel, DECAY_SHIFT + 2);
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp210f: Scalar Gather (winners from Exp210cx3) + Bytewise Permute + ADD
// But Bytewise-Permute is not necessary for ADD
void BitCanvas32::DoDelta_AVX512_experiment210f(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	//const __m512i permuteIndices =
	//	_mm512_set_epi8(
	//		3, 3, 3, 3,  // XX-XX
	//		3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
	//		3, 28, 3, 24, 3, 29, 3, 25, 3, 30, 3, 26, // P7-P6
	//		3, 20, 3, 16, 3, 21, 3, 17, 3, 22, 3, 18, // P5-P4
	//		3, 12, 3, 8, 3, 13, 3, 9, 3, 14, 3, 10, // P3-P2
	//		3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
	//	);

	//0..63     = sourceA bytes
	//64..127   = sourceB bytes
	const __m512i permuteIndices2 =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 8, 3, 4, 3, 9, 3, 5, 3, 0, 3, 6, // P9-P8
			3, 0x34, 3, 0x30, 3, 0x35, 3, 0x31, 3, 0x36, 3, 0x32, // P7-P6
			3, 0x24, 3, 0x20, 3, 0x25, 3, 0x21, 3, 0x26, 3, 0x22, // P5-P4
			3, 0x14, 3, 0x10, 3, 0x15, 3, 0x11, 3, 0x16, 3, 0x12, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	do
	{

// four scalar 32bit reads (LEADING WINNER)
		const dword_t pixelA1 = *pTransition++;
		const dword_t pixelB1 = *pTransition++;
		const dword_t pixelC1 = *pTransition++;
		const dword_t pixelD1 = *pTransition++;
		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;
		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;

		//
		// Read eight PackedPairs.
		//

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD12 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB1])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA1])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD1])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC1]))),
				1);

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD34 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB3])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA3])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD3])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC3]))),
				1);

		//
		// Convert directly to Arithmetic lanes.
		//
		const __m512i pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices2, pixelsABCD12); /* unpack pixels 12 */
		const __m512i pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices2, pixelsABCD34); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		const __m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		const __m512i high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		const __m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp210g: Scalar Gather + ADD (Exp210f - Bytewise-Permute load)
void BitCanvas32::DoDelta_AVX512_experiment210g(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 52, 50, 48, 1, 36, 34, 32, 1, 20, 18, 16, 1, 4, 2, 0
		);

	do
	{

// four scalar 32bit reads (LEADING WINNER)
		const dword_t pixelA1 = *pTransition++;
		const dword_t pixelB1 = *pTransition++;
		const dword_t pixelC1 = *pTransition++;
		const dword_t pixelD1 = *pTransition++;
		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;
		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;

		//
		// Read eight PackedPairs.
		//

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD12 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB1])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA1])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD1])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC1]))),
				1);

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD34 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB3])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA3])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD3])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC3]))),
				1);

		const __m512i pixels_12_unpacked = _mm512_unpacklo_epi8(pixelsABCD12, m_zero); /* unpack pixels 12 */
		const __m512i pixels_34_unpacked = _mm512_unpacklo_epi8(pixelsABCD34, m_zero); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		const __m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		const __m512i high_bits_sum_13 = _mm512_bsrli_epi128(pixel_sum_13_24, 8);
		const __m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp210h: Scalar Gather + ADD (Exp210f - Bytewise-Permute load and store)
void BitCanvas32::DoDelta_AVX512_experiment210h(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	do
	{

// four scalar 32bit reads (LEADING WINNER)
		const dword_t pixelA1 = *pTransition++;
		const dword_t pixelB1 = *pTransition++;
		const dword_t pixelC1 = *pTransition++;
		const dword_t pixelD1 = *pTransition++;
		const dword_t pixelA3 = pixelA1 + widthPixels;
		const dword_t pixelB3 = pixelB1 + widthPixels;
		const dword_t pixelC3 = pixelC1 + widthPixels;
		const dword_t pixelD3 = pixelD1 + widthPixels;

		//
		// Read eight PackedPairs.
		//

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD12 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB1])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA1])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD1])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC1]))),
				1);

		//
		// Lower 4 PackedPairs
		//
		const __m512i pixelsABCD34 =
			_mm512_inserti64x4(
				_mm512_zextsi256_si512(
					_mm256_set_m128i(
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelB3])),
						_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelA3])))),
				_mm256_set_m128i(
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelD3])),
					_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&readBase[pixelC3]))),
				1);

		const __m512i pixels_12_unpacked = _mm512_unpacklo_epi8(pixelsABCD12, m_zero); /* unpack pixels 12 */
		const __m512i pixels_34_unpacked = _mm512_unpacklo_epi8(pixelsABCD34, m_zero); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		const __m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		const __m512i high_bits_sum_13 = _mm512_bsrli_epi128(pixel_sum_13_24, 8);
		const __m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		const __m512i result8 = _mm512_packus_epi16(final_pixel, m_zero); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp211a: Vector Gather (Exp210f) + Bytewise Permute + ADD
void BitCanvas32::DoDelta_AVX512_experiment211a(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	const __m512i permuteIndices =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
			3, 28, 3, 24, 3, 29, 3, 25, 3, 30, 3, 26, // P7-P6
			3, 20, 3, 16, 3, 21, 3, 17, 3, 22, 3, 18, // P5-P4
			3, 12, 3, 8, 3, 13, 3, 9, 3, 14, 3, 10, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	do
	{
		//
		// Gather 8 PackedPairs.
		// Use only first 4.
		//
		const __m256i transitionIndices32 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));

		pTransition += 4;

		const __m512i transitionIndices64 = _mm512_cvtepu32_epi64(transitionIndices32);
		const __m512i bottomIndices64 = _mm512_add_epi64(transitionIndices64, _mm512_set1_epi64(widthPixels));

		__m512i pixels_12 = _mm512_i64gather_epi64(transitionIndices64, readBase, 4);
		__m512i pixels_34 = _mm512_i64gather_epi64(bottomIndices64, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		const __m512i pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_12); /* unpack pixels 12 */
		const __m512i pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_34); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		const __m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		const __m512i high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		const __m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		const __m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp211b: Vector Gather (Exp210f) + Bytewise Permute + ADD
// Increase Gather utilization.
void BitCanvas32::DoDelta_AVX512_experiment211b(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 8);

	const __m512i permuteIndices =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
			3, 28, 3, 24, 3, 29, 3, 25, 3, 30, 3, 26, // P7-P6
			3, 20, 3, 16, 3, 21, 3, 17, 3, 22, 3, 18, // P5-P4
			3, 12, 3, 8, 3, 13, 3, 9, 3, 14, 3, 10, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);

	const __m512i permuteIndices2 =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34, // P9-P8
			3, 60, 3, 56, 3, 61, 3, 57, 3, 62, 3, 58, // P15-P14
			3, 52, 3, 48, 3, 53, 3, 49, 3, 54, 3, 50, // P13-P12
			3, 44, 3, 40, 3, 45, 3, 41, 3, 46, 3, 42, // P11-P10
			3, 36, 3, 32, 3, 37, 3, 33, 3, 38, 3, 34 // P9-P8
			);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	do
	{
		//
		// Gather 8 PackedPairs.
		// Use all 8.
		//
		const __m256i transitionIndices32 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pTransition));

		pTransition += 8;

		const __m512i transitionIndices64 = _mm512_cvtepu32_epi64(transitionIndices32);
		const __m512i bottomIndices64 = _mm512_add_epi64(transitionIndices64, _mm512_set1_epi64(widthPixels));

		const __m512i pixels_12 = _mm512_i64gather_epi64(transitionIndices64, readBase, 4);
		const __m512i pixels_34 = _mm512_i64gather_epi64(bottomIndices64, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		__m512i pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_12); /* unpack pixels 12 */
		__m512i pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices, pixels_34); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		__m512i high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		__m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		__m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;

		//
		// Convert directly to Arithmetic lanes.
		//
		pixels_12_unpacked = _mm512_permutexvar_epi8(permuteIndices2, pixels_12); /* unpack pixels 12 */
		pixels_34_unpacked = _mm512_permutexvar_epi8(permuteIndices2, pixels_34); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 8));
}

// Exp211c: Port Exp204e, combine with Vector Gather (Exp210f) + Bytewise Permute + ADD
void BitCanvas32::DoDelta_AVX512_experiment211c(const PIXELMAP* lpTransitionTable)
{
	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 4);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 52, 50, 48, 1, 36, 34, 32, 1, 20, 18, 16, 1, 4, 2, 0
		);

	do
	{
		//
		// Gather 8 PackedPairs (four tops, four bottoms).
		// Use all 8.
		//
		// Each TT entry references:
		//
		//     P1|P2
		//     P3|P4
		//
		// Expand:
		//     TT1 TT2 TT3 TT4
		// to:
		//     TT1 TT1+width
		//     TT2 TT2+width
		//     TT3 TT3+width
		//     TT4 TT4+width
		//
		// Gather:
		//     P1|P2   P3|P4
		//     P5|P6   P7|P8
		//     P9|P10  P11|P12
		//     P13|P14 P15|P16

		// Load 4 TT indices
		const __m256i pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(pTransition)));
		const __m512i pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);

		pTransition += 4;

		// Expand: TT1 TT2 TT3 TT4
		// to:     TT1 TT1+width TT2 TT2+width TT3 TT3+width TT4 TT4+width
		const __m512i permuteIndicesTT = _mm512_setr_epi64(0, 0, 1, 1, 2, 2, 3, 3);
		const __m512i pixel13Indices64 = _mm512_permutexvar_epi64(permuteIndicesTT, pixel1Indices64);
		const __m512i gatherIndices = _mm512_add_epi64(pixel13Indices64, _mm512_set_epi64(widthPixels, 0, widthPixels, 0, widthPixels, 0, widthPixels, 0));

		const __m512i pixels_1234_raw = _mm512_i64gather_epi64(gatherIndices, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		__m512i pixels_12_unpacked = _mm512_unpacklo_epi8(pixels_1234_raw, m_zero); /* unpack pixels 12 */
		__m512i pixels_34_unpacked = _mm512_unpackhi_epi8(pixels_1234_raw, m_zero); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		__m512i high_bits_sum_13 = _mm512_bsrli_epi128(pixel_sum_13_24, 8);
		__m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		__m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Four output pixels.
		//
		_mm_store_si128(reinterpret_cast<__m128i*>(pWrite), _mm512_castsi512_si128(result8));
		pWrite += 4;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 4));
}

// Exp211d: Vector Gather (Exp210f) + Bytewise Permute + ADD (SlidingWindow1StageVariant)
void BitCanvas32::DoDelta_AVX512_experiment211d_1Stage(const PIXELMAP* lpTransitionTable)
{
	//0..63     = sourceA bytes
	//64..127   = sourceB bytes
	const __m512i permuteIndices_Stage0top =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 64, 3, 68, 3, 65, 3, 69, 3, 66, 3, 70, // P9-P8
			3, 48, 3, 52, 3, 49, 3, 53, 3, 50, 3, 54, // P7-P6
			3, 32, 3, 36, 3, 33, 3, 37, 3, 34, 3, 38, // P5-P4
			3, 16, 3, 20, 3, 17, 3, 21, 3, 18, 3, 22, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2 // P1-P0
		);
	const __m512i permuteIndices_Stage0bot =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 72, 3, 76, 3, 73, 3, 77, 3, 74, 3, 78, // P9-P8
			3, 56, 3, 60, 3, 57, 3, 61, 3, 58, 3, 62, // P7-P6
			3, 40, 3, 44, 3, 41, 3, 45, 3, 42, 3, 46, // P5-P4
			3, 24, 3, 28, 3, 25, 3, 29, 3, 26, 3, 30, // P3-P2
			3, 8, 3, 12, 3, 9, 3, 13, 3, 10, 3, 14 // P1-P0
		);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 8);

	do
	{
		// Stage0
		//
		// Gather 16 PackedPairs (eight tops, eight bottoms).
		// Use 10.
		//
		// Each TT entry references:
		//
		//     P0|P1
		//     P2|P3
		//
		// Expand:
		//     TT0 TT1 TT2 TT3
		// to:
		//     TT0 TT0+width
		//     TT1 TT1+width
		//     TT2 TT2+width
		//     TT3 TT3+width
		//
		// Gather:
		//     P0|P1   P2|P3
		//     P4|P5   P6|P7
		//     P8|P9   P10|P11
		//     P12|P13 P14|P15

		// Expand:
		//     TT4 TT5 TT6 TT7
		// to:
		//     TT4 TT4+width
		//     TT5 TT5+width
		//     TT6 TT6+width
		//     TT7 TT7+width
		//
		// Gather:
		//     P16|P17 P18|P19
		//     P20|P21 P22|P23
		//     P24|P25 P26|P27
		//     P28|P29 P30|P31

		// Load 4 TT indices
		__m256i pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(pTransition)));
		__m512i pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);
		pTransition += 4;

		// Expand: TT0 TT1 TT2 TT3
		// to:     TT0 TT0+width TT1 TT1+width TT2 TT2+width TT3 TT3+width
		const __m512i permuteIndicesTT = _mm512_setr_epi64(0, 0, 1, 1, 2, 2, 3, 3);
		__m512i pixel13Indices64 = _mm512_permutexvar_epi64(permuteIndicesTT, pixel1Indices64);
		__m512i gatherIndices = _mm512_add_epi64(pixel13Indices64, _mm512_set_epi64(widthPixels, 0, widthPixels, 0, widthPixels, 0, widthPixels, 0));

		const __m512i pixels_1234_raw = _mm512_i64gather_epi64(gatherIndices, readBase, 4);

		// Load 4 TT indices
		pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(pTransition)));
		pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);
		//pTransition += 4;
		pTransition += 1;

		// Expand: TT4 TT5 TT6 TT7
		// to:     TT4 TT4+width TT5 TT5+width TT6 TT6+width TT7 TT7+width
		pixel13Indices64 = _mm512_permutexvar_epi64(permuteIndicesTT, pixel1Indices64);
		gatherIndices = _mm512_add_epi64(pixel13Indices64, _mm512_set_epi64(widthPixels, 0, widthPixels, 0, widthPixels, 0, widthPixels, 0));
		const __m512i pixels_5678_raw = _mm512_i64gather_epi64(gatherIndices, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		__m512i pixels_12_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage0top, pixels_5678_raw); /* unpack pixels 12 */
		__m512i pixels_34_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage0bot, pixels_5678_raw); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		__m512i high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		__m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		__m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Five output pixels.
		//
		memcpy(pWrite, &result8, 20);
		pWrite += 5;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 8));
}

// Exp211d: Vector Gather (Exp210f) + Bytewise Permute + ADD (SlidingWindow3StageVariant)
void BitCanvas32::DoDelta_AVX512_experiment211d(const PIXELMAP* lpTransitionTable)
{
	//0..63     = sourceA bytes
	//64..127   = sourceB bytes
	const __m512i permuteIndices_Stage0top =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 64, 3, 68, 3, 65, 3, 69, 3, 66, 3, 70, // P9-P8
			3, 48, 3, 52, 3, 49, 3, 53, 3, 50, 3, 54, // P7-P6
			3, 32, 3, 36, 3, 33, 3, 37, 3, 34, 3, 38, // P5-P4
			3, 16, 3, 20, 3, 17, 3, 21, 3, 18, 3, 22, // P3-P2
			3, 4, 3, 0, 3, 5, 3, 1, 3, 6, 3, 2        // P1-P0
		);
	const __m512i permuteIndices_Stage0bot =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 72, 3, 76, 3, 73, 3, 77, 3, 74, 3, 78, // P9-P8
			3, 56, 3, 60, 3, 57, 3, 61, 3, 58, 3, 62, // P7-P6
			3, 40, 3, 44, 3, 41, 3, 45, 3, 42, 3, 46, // P5-P4
			3, 24, 3, 28, 3, 25, 3, 29, 3, 26, 3, 30, // P3-P2
			3, 8, 3, 12, 3, 9, 3, 13, 3, 10, 3, 14    // P1-P0
		);

	const __m512i permuteIndices_Stage1top =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 80, 3, 84, 3, 81, 3, 85, 3, 82, 3, 86,  // P11-P10
			3, 64, 3, 68, 3, 65, 3, 69, 3, 66, 3, 70, // P19-P18
			3, 48, 3, 52, 3, 49, 3, 53, 3, 50, 3, 54, // P17-P16
			3, 32, 3, 36, 3, 33, 3, 37, 3, 34, 3, 38, // P15-P14
			3, 16, 3, 20, 3, 17, 3, 21, 3, 18, 3, 22  // P13-P12
		);
	const __m512i permuteIndices_Stage1bot =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 88, 3, 92, 3, 89, 3, 93, 3, 90, 3, 94, // P11-P10
			3, 72, 3, 76, 3, 73, 3, 77, 3, 74, 3, 78, // P19-P18
			3, 56, 3, 60, 3, 57, 3, 61, 3, 58, 3, 62, // P17-P16
			3, 40, 3, 44, 3, 41, 3, 45, 3, 42, 3, 46, // P15-P14
			3, 24, 3, 28, 3, 25, 3, 29, 3, 26, 3, 30  // P13-P12
		);

	const __m512i permuteIndices_Stage2top =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 96, 3, 100, 3, 97, 3, 101, 3, 98, 3, 102,  // P13-P12
			3, 80, 3, 84, 3, 81, 3, 85, 3, 82, 3, 86,  // P11-P10
			3, 64, 3, 68, 3, 65, 3, 69, 3, 66, 3, 70, // P19-P18
			3, 48, 3, 52, 3, 49, 3, 53, 3, 50, 3, 54, // P17-P16
			3, 32, 3, 36, 3, 33, 3, 37, 3, 34, 3, 38 // P15-P14
		);
	const __m512i permuteIndices_Stage2bot =
		_mm512_set_epi8(
			3, 3, 3, 3,  // XX-XX
			3, 104, 3, 108, 3, 105, 3, 109, 3, 106, 3, 110,  // P13-P12
			3, 88, 3, 92, 3, 89, 3, 93, 3, 90, 3, 94, // P11-P10
			3, 72, 3, 76, 3, 73, 3, 77, 3, 74, 3, 78, // P19-P18
			3, 56, 3, 60, 3, 57, 3, 61, 3, 58, 3, 62, // P17-P16
			3, 40, 3, 44, 3, 41, 3, 45, 3, 42, 3, 46 // P15-P14
		);

	const __m512i permuteStoreIndices =
		_mm512_set_epi8(
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			48, 52, 56, 1, 36, 40, 44, 1, 24, 28, 32, 1, 12, 16, 20, 1, 0, 4, 8
		);

	const __m512i m_zero = _mm512_setzero_si512();
	const __m512i decay_scale = _mm512_set1_epi16(16128); // 16128 = 63 * 256

	const dword_t* readBase = m_pReadBuffer32;

	dword_t* writeBase = m_pWriteBuffer32;
	const PIXELMAP* pTransition = lpTransitionTable;

	dword_t* pWrite = writeBase;

	const dword_t widthPixels = m_dwBufferWidth;
	const dword_t bufferLength = m_dwBufferWidth * m_dwBufferHeight;

	dword_t* pWriteEnd = writeBase + bufferLength - (bufferLength % 15);

	do
	{
		// Stage0
		//
		// Gather 16 PackedPairs (eight tops, eight bottoms).
		// Use 10.
		//
		// Each TT entry references:
		//
		//     P0|P1
		//     P2|P3
		//
		// Expand:
		//     TT0 TT1 TT2 TT3
		// to:
		//     TT0 TT0+width
		//     TT1 TT1+width
		//     TT2 TT2+width
		//     TT3 TT3+width
		//
		// Gather:
		//     P0|P1   P2|P3
		//     P4|P5   P6|P7
		//     P8|P9   P10|P11
		//     P12|P13 P14|P15

		// Expand:
		//     TT4 TT5 TT6 TT7
		// to:
		//     TT4 TT4+width
		//     TT5 TT5+width
		//     TT6 TT6+width
		//     TT7 TT7+width
		//
		// Gather:
		//     P16|P17 P18|P19
		//     P20|P21 P22|P23
		//     P24|P25 P26|P27
		//     P28|P29 P30|P31

		// Load 4 TT indices
		__m256i pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(pTransition)));
		__m512i pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);
		pTransition += 4;

		// Expand: TT0 TT1 TT2 TT3
		// to:     TT0 TT0+width TT1 TT1+width TT2 TT2+width TT3 TT3+width
		const __m512i permuteIndicesTT = _mm512_setr_epi64(0, 0, 1, 1, 2, 2, 3, 3);
		__m512i pixel13Indices64 = _mm512_permutexvar_epi64(permuteIndicesTT, pixel1Indices64);
		__m512i gatherIndices = _mm512_add_epi64(pixel13Indices64, _mm512_set_epi64(widthPixels, 0, widthPixels, 0, widthPixels, 0, widthPixels, 0));

		__m512i pixels_1234_raw = _mm512_i64gather_epi64(gatherIndices, readBase, 4);

		// Load 4 TT indices
		pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(pTransition)));
		pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);
		pTransition += 4;

		// Expand: TT4 TT5 TT6 TT7
		// to:     TT4 TT4+width TT5 TT5+width TT6 TT6+width TT7 TT7+width
		pixel13Indices64 = _mm512_permutexvar_epi64(permuteIndicesTT, pixel1Indices64);
		gatherIndices = _mm512_add_epi64(pixel13Indices64, _mm512_set_epi64(widthPixels, 0, widthPixels, 0, widthPixels, 0, widthPixels, 0));
		__m512i pixels_5678_raw = _mm512_i64gather_epi64(gatherIndices, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		__m512i pixels_12_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage0top, pixels_5678_raw); /* unpack pixels 12 */
		__m512i pixels_34_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage0bot, pixels_5678_raw); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		__m512i pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		__m512i high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		__m512i low_bits_sum_24 = pixel_sum_13_24;

		__m512i final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		__m512i result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Five output pixels.
		//
		memcpy(pWrite, &result8, 20);
		pWrite += 5;


		// Stage1:
		// Load 4 TT indices
		pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(pTransition)));
		pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);
		pTransition += 4;

		pixels_1234_raw = pixels_5678_raw;

		// Expand: TT4 TT5 TT6 TT7
		// to:     TT4 TT4+width TT5 TT5+width TT6 TT6+width TT7 TT7+width
		pixel13Indices64 = _mm512_permutexvar_epi64(permuteIndicesTT, pixel1Indices64);
		gatherIndices = _mm512_add_epi64(pixel13Indices64, _mm512_set_epi64(widthPixels, 0, widthPixels, 0, widthPixels, 0, widthPixels, 0));
		pixels_5678_raw = _mm512_i64gather_epi64(gatherIndices, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		pixels_12_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage1top, pixels_5678_raw); /* unpack pixels 12 */
		pixels_34_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage1bot, pixels_5678_raw); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Five output pixels.
		//
		memcpy(pWrite, &result8, 20);
		pWrite += 5;


		// Stage2:
		// Load 4 TT indices
		pixel1Indices32 = _mm256_zextsi128_si256(_mm_load_si128(reinterpret_cast<const __m128i*>(pTransition)));
		pixel1Indices64 = _mm512_cvtepu32_epi64(pixel1Indices32);
		pTransition += 3;

		pixels_1234_raw = pixels_5678_raw;

		// Expand: TT4 TT5 TT6 TT7
		// to:     TT4 TT4+width TT5 TT5+width TT6 TT6+width TT7 TT7+width
		pixel13Indices64 = _mm512_permutexvar_epi64(permuteIndicesTT, pixel1Indices64);
		gatherIndices = _mm512_add_epi64(pixel13Indices64, _mm512_set_epi64(widthPixels, 0, widthPixels, 0, widthPixels, 0, widthPixels, 0));
		pixels_5678_raw = _mm512_i64gather_epi64(gatherIndices, readBase, 4);

		//
		// Convert directly to Arithmetic lanes.
		//
		pixels_12_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage2top, pixels_5678_raw); /* unpack pixels 12 */
		pixels_34_unpacked = _mm512_permutex2var_epi8(pixels_1234_raw, permuteIndices_Stage2bot, pixels_5678_raw); /* unpack pixels 34 */

		//
		// Sum all 4 source pixels.
		//
		pixel_sum_13_24 = _mm512_add_epi16(pixels_12_unpacked, pixels_34_unpacked);
		high_bits_sum_13 = _mm512_srli_epi32(pixel_sum_13_24, 16);
		low_bits_sum_24 = pixel_sum_13_24;

		final_pixel = _mm512_add_epi16(high_bits_sum_13, low_bits_sum_24); /* sum the 2 sums */

		/* decay the buffer (ie: make it slightly darker than the average) */
		/* The basic idea is that "decay" is to take 63/64 of the final value of the pixel. */
		/* Since we already added 4 pixels, we *also* need to divide by 4 as well. */
		/* We can do this by multiplying by 63 and dividing by 256 to do both divisions at the same time. */
		final_pixel = _mm512_mulhi_epu16(final_pixel, decay_scale); // multiply by decay_factor (shift right (DECAY_SHIFT + 2) bits)

		result8 = _mm512_permutexvar_epi8(permuteStoreIndices, final_pixel); /* pack the average back into 32bit pixel format */

		//
		// Five output pixels.
		//
		memcpy(pWrite, &result8, 20);
		pWrite += 5;
	} while (pWrite < pWriteEnd);

	Exp200_ScalarTail(lpTransitionTable, bufferLength - (bufferLength % 15));
}

/****************************************************************************
 *
 * CopyTo8
 *
 ****************************************************************************/
void    BitCanvas32::CopyTo8(void* lpSurface, const dword_t nDeadSpace)
{
	byte_t* lpSurface2 = (byte_t*)lpSurface;
	dword_t* lpBuffer = m_pReadBuffer32;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = (byte_t)((
								RFromRGB32(*lpBuffer) +
								GFromRGB32(*lpBuffer) +
								BFromRGB32(*lpBuffer++)
								) / 3);
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}


/****************************************************************************
 *
 * CopyTo16 - the compiler already optimizes the loop to go backwards
 *
 ****************************************************************************/
void    BitCanvas32::CopyTo16(void* lpSurface, const dword_t nDeadSpace)
{
	word_t* lpSurface2 = (word_t*)lpSurface;
	dword_t* lpBuffer = m_pReadBuffer32;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = (word_t)RGB16(
										r32to16(RFromRGB32(*lpBuffer)),
										g32to16(GFromRGB32(*lpBuffer)),
										b32to16(BFromRGB32(*lpBuffer++))
										);
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}


/****************************************************************************
 *
 * CopyTo24
 *
 ****************************************************************************/
void    BitCanvas32::CopyTo24(void* lpSurface, const dword_t nDeadSpace)
{
	byte_t* lpSurface2 = (byte_t*)lpSurface;
	byte_t* lpBuffer = m_pReadBuffer8;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = *lpBuffer++;
			*lpSurface2++ = *lpBuffer++;
			*lpSurface2++ = *lpBuffer++;
			lpBuffer++;
		}

		//skip over the cache area
		lpSurface2 += 3 * nDeadSpace;
	}
}

/****************************************************************************
 *
 * CopyTo32
 *
 ****************************************************************************/
void    BitCanvas32::CopyTo32(void* lpSurface, const dword_t nDeadSpace)
{
	dword_t* lpSurface2 = (dword_t*)lpSurface;
	dword_t* lpBuffer = m_pReadBuffer32;

	COPYTO_HEIGHT_LOOP
	{
		COPYTO_WIDTH_LOOP
		{
			//assign the value to the surface
			*lpSurface2++ = *lpBuffer++;
		}

		//skip over the cache area
		lpSurface2 += nDeadSpace;
	}
}


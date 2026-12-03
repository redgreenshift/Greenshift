/*
 *  Copyright (C) 2026 Jared Ivey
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
#include "pch.h"
#define UNIT_TEST 1 // Conditionally change BitCanvas so we can call private/protected methods
#include "../Project Greenshift.h"
#include "CppUnitTest.h"
#include <cstdint>
#include <format>
#include <functional>
#include "../MyDictionary.h"
#include "../Expression.h"
#include "../ColorUtils.hpp"
#include "../HighResolutionTimer.h"
#include "../MTRand.hpp"
#include "../GForceFunctions.cpp"
#include "../Greenshift.cpp"
#include "../FilingClerk.cpp"
#include "../BitCanvas.h"
#include "../MetaConfig.cpp"
#include "../DeltaField.cpp"
#include "../MetaDeltaField.cpp"
#include "../VectorGraphic.cpp"
#include "../MetaWaveShape.cpp"
#include "../Particle.cpp"
#include "../MetaParticle.cpp"
#include "../ThreadedEntity.cpp"
#include "../TweenThread.cpp"
#include "../DeltaTween.cpp"
#include "../Palette.h"
#include "../Palette.cpp"
#include "../MetaPalette.cpp"
#include "../WindowDevice.cpp"
#include "../WindowDeviceDX.cpp"
#include "../BitCanvas.cpp"
#include "../CpuFeatures.cpp"
#include "../detect.c"

#include <emmintrin.h> // SSE2 intrinsics
#include <memory>
#include <string>
#include <string.h>
#include <vector>
#include <Windows.h>

dword_t CalculateExpectedPackedDomainPixel(dword_t  srcPixel12, dword_t srcPixel34);

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GreenshiftUnitTest
{
	using PaletteInitializer =
		void (*)(BitCanvas*);

	using DoDeltaMethod8 =
		void (BitCanvas8::*)(const PIXELMAP*);
	using DoDeltaMethod16 =
		void (BitCanvas16::*)(const PIXELMAP*);
	using DoDeltaMethod32 =
		void (BitCanvas32::*)(const PIXELMAP*);
	using MathKernel128_2 = __m128i (*)(__m128i, __m128i);
	using MathKernel128_4 = __m128i (*)(__m128i, __m128i, __m128i, __m128i);
	using MathKernel256_2 = __m256i (*)(__m256i, __m256i);
	using MathKernel256_4 = __m256i (*)(__m256i, __m256i, __m256i, __m256i);

	TEST_CLASS(BitCanvasUT)
	{
		static BitCanvas* m_pBitCanvas32;
		static BitCanvas* m_pBitCanvas16;
		static BitCanvas* m_pBitCanvas16Drift;
		static BitCanvas* m_pBitCanvas8;
		static BitCanvas* m_pBitCanvas8BitCurve;
		HighResolutionTimer timer;

		static void InitCanvas(BitCanvas** ppBitCanvas, size_t bitDepth, size_t width, size_t height)
		{
			//error_t err = SUCCESS;

			MyDictionary<mychar_t*> dConfig;

			//dConfig.SetValue("screen_depth", strDepth.c_str());
			//dConfig.SetValue("canvas_depth", strDepth.c_str());
			//dConfig.SetValue("buffer_width", "800");
			//dConfig.SetValue("buffer_height", "600");
			//dConfig.SetValue("canvas_width", "512");
			//dConfig.SetValue("canvas_height", "512");
			//dConfig.SetValue("canvas_aspect", "1");
			//dConfig.SetValue("window_width", "800");
			//dConfig.SetValue("window_height", "600");
			//dConfig.SetValue("screen_width", "800");
			//dConfig.SetValue("screen_height", "600");
			//dConfig.SetValue("show_debug_info", "0");
			//dConfig.SetValue("show_framerate", "0");
			//dConfig.SetValue("fullscreen", "0");
			//dConfig.SetValue("maximum_frames", "22");
			//dConfig.SetValue("default_frames", "22");
			//dConfig.SetValue("tween_repeat", "4");
			//dConfig.SetValue("plain_repeat", "1");
			//dConfig.SetValue("overlay_mode", "0");
			//dConfig.SetValue("overlay_color_key", "0");

			std::string strDepth = std::format("{0}", bitDepth);
			std::string strWidth = std::format("{0}", width);
			std::string strHeight = std::format("{0}", height);

			dConfig.SetValue("screen_depth", strdup(strDepth.c_str()));
			dConfig.SetValue("canvas_depth", strdup(strDepth.c_str()));
			dConfig.SetValue("buffer_width", strdup("800"));
			dConfig.SetValue("buffer_height", strdup("600"));
			dConfig.SetValue("canvas_width", strdup(strWidth.c_str()));
			dConfig.SetValue("canvas_height", strdup(strHeight.c_str()));
			dConfig.SetValue("canvas_aspect", strdup("1"));
			dConfig.SetValue("window_width", strdup("800"));
			dConfig.SetValue("window_height", strdup("600"));
			dConfig.SetValue("screen_width", strdup("800"));
			dConfig.SetValue("screen_height", strdup("600"));
			dConfig.SetValue("show_debug_info", strdup("0"));
			dConfig.SetValue("show_framerate", strdup("0"));
			dConfig.SetValue("fullscreen", strdup("0"));
			dConfig.SetValue("maximum_frames", strdup("22"));
			dConfig.SetValue("default_frames", strdup("22"));
			dConfig.SetValue("tween_repeat", strdup("4"));
			dConfig.SetValue("plain_repeat", strdup("1"));
			dConfig.SetValue("overlay_mode", strdup("0"));
			dConfig.SetValue("overlay_color_key", strdup("0"));

			//WindowDevice::New(hInstance, &window_device, "CS4451_a3 - Ray Tracer", &dConfig, NULL, NULL, NULL);
			BitCanvas::New(ppBitCanvas, &dConfig, NULL, NULL);


			SetDistinctChannelPalette(*ppBitCanvas);
		}

		/**@brief
		 * Initializes a palette for validating color-channel correctness.
		 *
		 * Grayscale palettes (R == G == B) are useful when measuring fade
		 * curves and decay behavior, but can conceal bugs such as swapped
		 * channels, incorrect masks, or incorrect bit shifts because all
		 * channels contain the same value.
		 *
		 * This palette intentionally assigns different red, green, and blue
		 * values to every entry so channel-related bugs become obvious.
		 * It is primarily used when verifying that baseline, optimized,
		 * intrinsic, and assembly implementations produce identical results.
		 */
		static void SetDistinctChannelPalette(BitCanvas* pBitCanvas)
		{
			Palette palette;
			byte_t i = 0;
			do
			{
				byte_t r = static_cast<byte_t>(255 - i);
				byte_t g = static_cast<byte_t>(i);
				byte_t b = ((255 - i) + 127) % 256;
				Assert::AreNotEqual(r, g, L"Every channel should be distinct");
				Assert::AreNotEqual(r, b, L"Every channel should be distinct");
				palette.SetPaletteEntry(i, RGB32(r, g, b));
			} while (i++ != 255);
			pBitCanvas->SetPalette(&palette);
		}

		static void SetGrayscalePalette(BitCanvas* pBitCanvas)
		{
			Palette palette;
			byte_t i = 0;
			do
			{
				palette.SetPaletteEntry(i, RGB32(i, i, i));
			} while (i++ != 255);
			pBitCanvas->SetPalette(&palette);
		}

		static void SetPrimaryColorCyclePalette(BitCanvas* pBitCanvas)
		{
			Palette palette;
			byte_t i = 0;
			do
			{
				switch (i % 3)
				{
				case 0:
					palette.SetPaletteEntry(i, RGB32(255, 0, 0));
					break;

				case 1:
					palette.SetPaletteEntry(i, RGB32(0, 255, 0));
					break;

				case 2:
					palette.SetPaletteEntry(i, RGB32(0, 0, 255));
					break;
				}
			} while (i++ != 255);
			pBitCanvas->SetPalette(&palette);
		}

		static void SetBitBoundaryPalette(BitCanvas* pBitCanvas)
		{
			Palette palette;

			static const rgb32_t testColors[] =
			{
				RGB32(0,   0,   0),   // all bits clear
				RGB32(255, 255, 255),   // all bits set

				RGB32(248,   0,   0),   // max 5-bit red
				RGB32(255,   0,   0),   // red saturation

				RGB32(0, 252,   0),   // max 6-bit green
				RGB32(0, 255,   0),   // green saturation

				RGB32(0,   0, 248),   // max 5-bit blue
				RGB32(0,   0, 255),   // blue saturation

				RGB32(128, 128, 128),   // middle values

				RGB32(8,   4,   8),   // low nonzero values

				RGB32(248, 252, 248),   // RGB565 max values

				RGB32(248, 252,   0),   // red+green
				RGB32(248,   0, 248),   // red+blue
				RGB32(0, 252, 248),   // green+blue

				RGB32(255, 127,   0),
				RGB32(127, 255,   0),
			};

			constexpr size_t cColors =
				sizeof(testColors) /
				sizeof(testColors[0]);

			byte_t i = 0;
			do
			{
				palette.SetPaletteEntry(
					i,
					testColors[i % cColors]);
			} while (i++ != 255);

			pBitCanvas->SetPalette(&palette);
		}

		static void InitCanvas(BitCanvas** ppBitCanvas, size_t bitDepth)
		{
			InitCanvas(ppBitCanvas, bitDepth, 512, 512);
		}

		static void InitCanvas32()
		{
			InitCanvas(&m_pBitCanvas32, 32);
		}

		static void InitCanvas16()
		{
			InitCanvas(&m_pBitCanvas16, 16);
		}

		static void InitCanvas8()
		{
			InitCanvas(&m_pBitCanvas8, 8);
		}

	public:
		TEST_CLASS_INITIALIZE(ClassSetup)
		{
			// Runs ONCE before any test in this class
			Logger::WriteMessage("Class setup...\n");
			InitCanvas32();
			InitCanvas16();
			InitCanvas8();
		}

		TEST_CLASS_CLEANUP(ClassCleanup)
		{
			// Runs ONCE after all tests in this class
			Logger::WriteMessage("Class cleanup...\n");
			delete m_pBitCanvas32;
			m_pBitCanvas32 = nullptr;
			delete m_pBitCanvas16;
			m_pBitCanvas16 = nullptr;
			delete m_pBitCanvas8;
			m_pBitCanvas8 = nullptr;
			delete m_pBitCanvas16Drift;
			m_pBitCanvas16Drift = nullptr;
			delete m_pBitCanvas8BitCurve;
			m_pBitCanvas8BitCurve = nullptr;
		}

		TEST_METHOD(TestBitCanvas32ADrawing1)
		{
			SetDistinctChannelPalette(m_pBitCanvas32);
			m_pBitCanvas32->PutPixel(0, 0, 32, 128);

			dword_t dwWidth = 0;
			dword_t dwHeight = 0;
			dword_t dwPixelFormat = 0;
			void * pPixelData = m_pBitCanvas32->GetPixelMemory(&dwWidth, &dwHeight, &dwPixelFormat); // This gets the WRITE BUFFER

			Assert::AreEqual(RGB32(255 - 128, 128, ((255 - 128) + 127) % 256), *(rgb32_t*)pPixelData);
		}

		void FillTransitionTable(PIXELMAP* pTransitionTable, size_t width, size_t height)
		{
			size_t cPixelMap = width * height;

			for (dword_t c = 0; c < cPixelMap; ++c)
			{
				pTransitionTable[c] = (c + width + 1) % cPixelMap;
			}
		}

		ContiguousAlignedMemory CreateAlignedTransitionTable(size_t width, size_t height)
		{
			ContiguousAlignedMemory m_transitionTableStorage;
			size_t cPixelMap = width * height;

			error_t err = m_transitionTableStorage.Allocate(
				1 /*dwNumPages*/,
				sizeof(PIXELMAP) * cPixelMap + 64, // Add padding to the end, so we can read past the end of the buffer
				MemoryAlignment::Bytes64);

			Assert::IsTrue(err == SUCCESS, L"Error allocating memory!");

			FillTransitionTable((PIXELMAP*)m_transitionTableStorage.Page(0), width, height);

			return m_transitionTableStorage;
		}

		void BenchmarkDoDelta(
			const wchar_t* name,
			std::function<void()> fn)
		{
			timer.Start();
			for (uint32_t i = 0; i < maxBenchmarkIterations; ++i)
			{
				fn();
			}
			timer.Stop();

			std::wstring s =
				std::format(L"{0} Elapsed ms = {1}\n",
					name,
					std::to_wstring(timer.StoppedMilliseconds()));
			Logger::WriteMessage(s.c_str());
		}

		void ResetBenchmarkCanvas(BitCanvas* pBitCanvas, MTRand& rng)
		{
			size_t bufferLength = pBitCanvas->BufferWidth() * pBitCanvas->BufferHeight();

			for (dword_t pixelOffset = 0; pixelOffset < bufferLength; ++pixelOffset)
			{
				byte_t c = static_cast<byte_t>(rng.randInt(255));
				pBitCanvas->PutPixel(pixelOffset, c);
			}
		}

		void FillCanvas(BitCanvas* pBitCanvas, byte_t color)
		{
			size_t bufferLength = pBitCanvas->BufferWidth() * pBitCanvas->BufferHeight();

			for (dword_t pixelOffset = 0; pixelOffset < bufferLength; ++pixelOffset)
			{
				pBitCanvas->PutPixel(pixelOffset, color);
			}
		}

		void DrawRandomPixels(BitCanvas* pBitCanvas32, MTRand& rng)
		{
			constexpr size_t c_MinLines = 25;
			constexpr size_t c_AdditionalLines = 25;
			size_t numLines = c_MinLines + rng.randInt(c_AdditionalLines);

			for (size_t i = 0; i < numLines; ++i)
			{
				value_t x1 = static_cast<value_t>((rng.rand() * 2.0) - 1.0),
					y1 = static_cast<value_t>((rng.rand() * 2.0) - 1.0),
					x2 = static_cast<value_t>((rng.rand() * 2.0) - 1.0),
					y2 = static_cast<value_t>((rng.rand() * 2.0) - 1.0),
					line_width = static_cast<value_t>(rng.randInt(5));
				byte_t c = static_cast<byte_t>(rng.randInt(255));
				pBitCanvas32->DrawLine(x1, y1, x2, y2, line_width, c);
			}
		}

		/*********************************************************
		* THIRTY TWO BIT BENCHMARKS
		*/
#if GS_LONG_BENCHMARKS
		const size_t maxBenchmarkIterations = 20000;
#else
		const size_t maxBenchmarkIterations = 100;
#endif
		const uint32_t c_seed = 12345;

		TEST_METHOD(TestBitCanvas32BenchmarkCPP)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit CPP_BASELINE",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng); // Draw to Write buffer
					pBitCanvas->FlipBuffers(); // Swap the read and write buffers

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_cpp_BASELINE((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkMMXint)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit MMX_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_MMX_Intrinsics((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkMMXasm)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit MMX_ASSEMBLY",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_MMX_Assembly((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp0ai)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment0ai_FIXED((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp0human)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment0human_Intrinsics_FIXED((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp0human2)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment0human2((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp0human3)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment0human3((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp200a_BASELINE)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment200a_BASELINE((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp201a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment201a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp201b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment201b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp202a_BASELINE)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment202a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203d)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203e)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203e((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_d)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_e)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_e((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_d_local)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_d_local((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_e_local)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_e_local((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_d_loc_p)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_d_loc_p((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_e_loc_p)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_e_loc_p((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_e_loc_p2)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_e_loc_p2((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_d_loc_p3)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_d_loc_p3((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_e_loc_p3)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_e_loc_p3((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkSSE2Exp203f_e_loc_p4)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_SSE2_experiment203f_e_loc_p4((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp204a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment204a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp204b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment204b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp204c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment204c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		// PATHOLOGICALLY BAD: Took 1.3 minutes to run, over 10x longer.
		//TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp204d)
		//{
		//	MTRand rng(c_seed);
		//	BitCanvas* pBitCanvas = m_pBitCanvas32;
		//	size_t dwWidth = pBitCanvas->BufferWidth();
		//	size_t dwHeight = pBitCanvas->BufferHeight();
		//	auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

		//	ResetBenchmarkCanvas(pBitCanvas, rng);

		//	BenchmarkDoDelta(
		//		L"32bit AVX2_INTRINSICS",
		//		[&]()
		//		{
		//			DrawRandomPixels(pBitCanvas, rng);
		//			pBitCanvas->FlipBuffers();

		//			pBitCanvas->PrepareForDoDelta();
		//			static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment204d((PIXELMAP*)transitionTable.Page(0));
		//			pBitCanvas->FinalizeDoDelta();
		//		});
		//}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp204e)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment204e((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp205a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment205a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp206a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment206a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp206b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment206b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp206c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment206c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp207a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment207a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp207b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment207b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp208a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment208a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp209a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment209a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp209b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment209b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX2Exp209cx3)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX2_experiment209cx3((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210cx3)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210cx3((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210d)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210e)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210e((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210f)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210f((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210g)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210g((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp210h)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment210h((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp211a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment211a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp211b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment211b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp211c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment211c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas32BenchmarkAVX512Exp211d)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas32;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"32bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas32*>(pBitCanvas)->DoDelta_AVX512_experiment211d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}


		/************************************************************************
		* SIXTEEN BIT BENCHMARKS
		*/

		TEST_METHOD(TestBitCanvas16BenchmarkCPP)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit CPP_BASELINE",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng); // Draw to Write buffer
					pBitCanvas->FlipBuffers(); // Swap the read and write buffers

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_cpp_BASELINE_WITH_DECAY_63((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkCPPOptimized)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit CPP_OPTIMIZED",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_cpp_OPTIMIZED_WITH_DECAY_63((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkCPPGreenshiftCorrection)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit Opt Green Correct",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_cpp_OPTIMIZED_WITH_DECAY_63_AND_GREENSHIFT_CORRECTION((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}


		TEST_METHOD(TestBitCanvas16BenchmarkSSE2Exp1)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT1",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSE2_experiment1((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSE2Exp2)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT2",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSE2_experiment2((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSE2Exp4)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT4",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSE2_experiment4((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSE41Exp5)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE41_EXPERIMENT5",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSE41_experiment5((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSE2Exp5b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT5b",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSE2_experiment5b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSE2Exp5c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT5c",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSE41_experiment5c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSSE3Exp5d_Shift)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT5d",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSSE3_experiment5d_Shift((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSSE3Exp5d_Mask)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT5d",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSSE3_experiment5d_Mask((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSE41Exp6)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE41_EXPERIMENT6",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSE41_experiment6((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSSE3Exp6b_Mask)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT6b",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSSE3_experiment6b_Mask((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkSSSE3Exp6b_Shift)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit SSE2_EXPERIMENT6b",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_SSSE3_experiment6b_Shift((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp7a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT7a",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment7a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp7bA)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT7bA",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment7bA((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp7bB1)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT7bB1",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment7bB1((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp7bB2)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT7bB2",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment7bB2((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp7c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT7c",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment7c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp7d_Mask)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT7dMask",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment7d_Mask((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp7d_Shift)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT7dShift",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment7d_Shift((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp8a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT8a",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment8a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp8b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT8b",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment8b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX2Exp8c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX2_EXPERIMENT8c",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX2_experiment8c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}


		TEST_METHOD(TestBitCanvas16BenchmarkAVX512Exp10a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX512_EXPERIMENT10a",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX512_experiment10a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX512Exp11a_Mask)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX512_EXPERIMENT11a",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX512_experiment11a_Mask((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas16BenchmarkAVX512Exp11a_Shift)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas16;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"16bit AVX512_EXPERIMENT11a",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)->DoDelta_AVX512_experiment11a_Shift((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}


		/*************************************************************************
		* EIGHT BIT BENCHMARKS
		*/

		TEST_METHOD(TestBitCanvas8BenchmarkCPP_BASELINE)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit CPP_BASELINE",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng); // Draw to Write buffer
					pBitCanvas->FlipBuffers(); // Swap the read and write buffers

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_cpp_BASELINE((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkCPPOptimized)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit CPP_OPTIMIZED",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_cpp_OPTIMIZED((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkCPPHistoricalExperiment1)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit CPP_Exp1",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_cpp_historicalExperiment((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp100_BASELINE)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment100_BASELINE((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp100a_NoCorrection)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment100a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp100b_WithCorrection)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment100b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp100c_Interleaved)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment100c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp100d_Multiply)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment100d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp100e_MultiplyInterleaved)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment100e((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE41Exp100f_Wide32Multiply)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE41_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE41_experiment100f((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp101a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment101a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSSE3Exp102a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSSE3_experiment102a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkSSE2Exp102b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit SSE2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_SSE2_experiment102b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp103a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment103a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp103b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment103b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp103c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment103c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp103d)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment103d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp103e)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment103e((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp103f)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment103f((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp103g)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment103g((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX512Exp104a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX512_experiment104a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX512Exp104b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX512_experiment104b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX512Exp104c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX512_experiment104c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX512Exp104d)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX512_experiment104d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX512Exp104e)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX512_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX512_experiment104e((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp106a)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment106a((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp106b)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment106b((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp106c)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment106c((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}

		TEST_METHOD(TestBitCanvas8BenchmarkAVX2Exp106d)
		{
			MTRand rng(c_seed);
			BitCanvas* pBitCanvas = m_pBitCanvas8;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			ResetBenchmarkCanvas(pBitCanvas, rng);

			BenchmarkDoDelta(
				L"8bit AVX2_INTRINSICS",
				[&]()
				{
					DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas8*>(pBitCanvas)->DoDelta_AVX2_experiment106d((PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});
		}


		/// <summary>
		/// Performs a drift analysis by simulating the lifetime of 5-bit and 6-bit values under repeated averaging, then logs the average lifetimes and their ratio.
		///
		///     5-bit average lifetime = 4.161290
		///     6 - bit average lifetime = 5.095238
		///     Ratio = 1.224437
		/// </summary>
		TEST_METHOD(GreenshiftDriftAnalysis)
		{
			auto ComputeLifetime =
				[](uint32_t initialValue)
				{
					uint32_t value = initialValue;
					uint32_t iterations = 0;

					while (value != 0)
					{
						// Simulate averaging:
						// two pixels have this value,
						// two pixels are black.
						value = (value + value) >> 2;

						++iterations;
					}

					return iterations;
				};

			uint64_t normal5Total = 0;
			uint64_t normal6Total = 0;

			for (uint32_t v = 1; v <= 31; ++v)
			{
				normal5Total += ComputeLifetime(v);
			}

			for (uint32_t v = 1; v <= 63; ++v)
			{
				normal6Total += ComputeLifetime(v);
			}

			double avg5 =
				static_cast<double>(normal5Total) / 31.0;

			double avg6 =
				static_cast<double>(normal6Total) / 63.0;

			double ratio = avg6 / avg5;

			std::wstring s =
				L"5-bit average lifetime = " +
				std::to_wstring(avg5) +
				L"\n6-bit average lifetime = " +
				std::to_wstring(avg6) +
				L"\nRatio = " +
				std::to_wstring(ratio);

			Logger::WriteMessage(s.c_str());
		}

		/// <summary>
		/// Unit test method that computes and logs the 'lifetime' of two values using a custom ComputeLifetime lambda function.
		///
		///     Red lifetime = 5
		///     Green lifetime = 6
		///     Ratio = 1.200000
		/// </summary>
		TEST_METHOD(GreenshiftExtremes)
		{
			auto ComputeLifetime =
				[](uint32_t value)
				{
					uint32_t iterations = 0;

					while (value != 0)
					{
						value = (value + value) >> 2;
						++iterations;
					}

					return iterations;
				};

			uint32_t redLifetime =
				ComputeLifetime(31);

			uint32_t greenLifetime =
				ComputeLifetime(63);

			std::wstring s =
				L"Red lifetime = " +
				std::to_wstring(redLifetime) +
				L"\nGreen lifetime = " +
				std::to_wstring(greenLifetime) +
				L"\nRatio = " +
				std::to_wstring(
					static_cast<double>(greenLifetime) /
					static_cast<double>(redLifetime));

			Logger::WriteMessage(s.c_str());
		}

		TEST_METHOD(TestBitCanvas16FadeToBlack)
		{
			//MTRand rng(c_seed);
			delete m_pBitCanvas16Drift;
			m_pBitCanvas16Drift = nullptr;
			InitCanvas(&m_pBitCanvas16Drift, 16, 4, 4);
			BitCanvas* pBitCanvas = m_pBitCanvas16Drift;
			size_t dwWidth = pBitCanvas->BufferWidth();
			size_t dwHeight = pBitCanvas->BufferHeight();
			auto transitionTable = CreateAlignedTransitionTable(dwWidth, dwHeight);

			SetGrayscalePalette(pBitCanvas);

			FillCanvas(pBitCanvas, 255);
			pBitCanvas->FlipBuffers();
			FillCanvas(pBitCanvas, 255);

			size_t frame_count = 0;

			BenchmarkDoDelta(
				L"16bit Fade to Black",
				[&]()
				{
					//DrawRandomPixels(pBitCanvas, rng);
					pBitCanvas->FlipBuffers();
					dword_t px = pBitCanvas->GetPixel(0); // This gets the READ BUFFER
					if (RGB32(0, 0, 0) != px)
						++frame_count;

					pBitCanvas->PrepareForDoDelta();
					static_cast<BitCanvas16*>(pBitCanvas)
						->DoDelta_cpp_BASELINE_WITH_DECAY_63(
							(PIXELMAP*)transitionTable.Page(0));
					pBitCanvas->FinalizeDoDelta();
				});

			pBitCanvas->FlipBuffers();
			dword_t px = pBitCanvas->GetPixel(0); // This gets the READ BUFFER

			Assert::AreEqual(RGB32(0, 0, 0), px);

			Assert::AreEqual(63u, frame_count);
		}

		void GetTotalMinMaxIntensity(BitCanvas* pBitCanvas, double& totalIntensity, byte_t& valMin, byte_t& valMax, size_t& pixelCount)
		{
			dword_t width; dword_t height; dword_t pixelFormat;

			byte_t* pPixels =
				static_cast<byte_t*>(
					pBitCanvas->GetPixelMemory(
						&width,
						&height,
						&pixelFormat));

			pixelCount =
				width * height;

			totalIntensity = 0.0;
			valMin = valMax = pPixels[0];

			for (size_t i = 0; i < pixelCount; ++i)
			{
				const byte pixel = pPixels[i];
				if (pixel > valMax)
					valMax = pixel;
				if (pixel < valMin)
					valMin = pixel;
				totalIntensity += pixel;
			}
		}

		/*
			What I'd really add is a helper that extracts the milestone frames:

			Frame when intensity first falls below:

			75%
			50%
			25%
			10%
			5%
			1%

			For example:

			8-bit:

			75% -> frame 48
			50% -> frame 102
			25% -> frame 193
			10% -> frame 311
			5% -> frame 405
			1% -> frame 622

			Then compare those against:

			16-bit 63/64
			16-bit 127/128
			16-bit 511/512

			Whichever set of milestone crossings is closest to the 8-bit reference is your best decay ratio.

			-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-
			-=-=-=- Long story short:  I'm abandoning this for now. -=-=-=-
			-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-

			BitCanvas8::DoDelta_With_Decay127 takes around 190 frames to fade to black.
			BitCanvas16::DoDelta_With_Decay63 takes around 62 frames to fade to black.
			BitCanvas16::DoDelta_With_Decay1023 takes around 62 frames to fade to black.
			There is no benefit to smaller decay rates, because we're limited by the bit precision in RGB565.
			I can't approximate the 8bit experience in 16bit mode.

			What I did find is that in RGB565 using Decay rate of 63/64 and starting with a white filled buffer:
				1) the RED and BLUE channels fade to 0 in 30 frames.
				2) the GREEN channel fades to 0 in 62 frames.

			If I use a decay rate of 14/15 for the GREEN channel,
			then it will fade at the same rate as the other channels,
			effectively eliminating the "greenshift" bug that the project is named after.

			The 14/15 rate created some awful visual artifacts, so I tried 15/16 instead.

			The 15/16 rate, GREEN fades to 0 after 32 frames, so fairly close. It looks
			correct, and is more easy to optimize with bit shifts, so that is the current
			contender for the "greenshift correction" algorithm.

			The biggest downside is that this further restricts the "time to 0" down to
			~30 frames, so straying even further from the desired 190 frames to match 8bit.

			It was a fun experiment, and now I have the data for "correcting"
			the greenshift effect, so I'll offer that as an option.
		*/
		TEST_METHOD(TestBitCanvas8FadeCurve)
		{
			constexpr size_t SAMPLE_INTERVAL = 1;
			constexpr size_t MAX_FRAMES = 200;
			constexpr size_t c_width = 4;
			constexpr size_t c_height = 4;

			std::vector<double> intensityCurve;

			//
			// Small canvas.
			//
			delete m_pBitCanvas8BitCurve;
			m_pBitCanvas8BitCurve = nullptr;
			InitCanvas(&m_pBitCanvas8BitCurve, 8, c_width, c_height);
			BitCanvas* pBitCanvas = m_pBitCanvas8BitCurve;

			//
			// Grayscale palette.
			//
			SetGrayscalePalette(pBitCanvas);

			//
			// Fill everything white.
			//
			FillCanvas(pBitCanvas, 255);
			pBitCanvas->FlipBuffers();
			FillCanvas(pBitCanvas, 255);

			ContiguousAlignedMemory transitionTable =
				CreateAlignedTransitionTable(c_width, c_height);

			double totalIntensity = 0.0;

			byte_t valMin, valMax;
			size_t pixelCount = 0;

			GetTotalMinMaxIntensity(pBitCanvas, totalIntensity, valMin, valMax, pixelCount);

			double valAvg = totalIntensity /
				static_cast<double>(pixelCount);

			std::string message = std::format("Avg:{0}, Min:{1}, Max:{2}, Total:{3}\n", valAvg, valMin, valMax, totalIntensity);
			Logger::WriteMessage(message.c_str());


			for (size_t frame = 0; frame < MAX_FRAMES; ++frame)
			{
				pBitCanvas->FlipBuffers();

				pBitCanvas->PrepareForDoDelta();
				static_cast<BitCanvas8*>(pBitCanvas)
					->DoDelta_cpp_BASELINE(
						(PIXELMAP*)transitionTable.Page(0));
				pBitCanvas->FinalizeDoDelta();

				if ((frame % SAMPLE_INTERVAL) == 0)
				{
					GetTotalMinMaxIntensity(pBitCanvas, totalIntensity, valMin, valMax, pixelCount);

					//if (frame == 0)
					{
						valAvg = totalIntensity /
							static_cast<double>(pixelCount);
						message = std::format("Frame{4}, Avg:{0}, Min:{1}, Max:{2}, Total:{3}\n", valAvg, valMin, valMax, totalIntensity, frame);
						Logger::WriteMessage(message.c_str());
					}


					//dword_t px = pBitCanvas->GetPixel(0);
					//intensityCurve.push_back(
					//	double(px) /
					//	static_cast<double>(255));
					intensityCurve.push_back(
						totalIntensity /
						static_cast<double>(pixelCount));
				}
			}

			std::wstring report;

			report += L"8-bit fade curve\n";

			for (size_t i = 0; i < intensityCurve.size(); ++i)
			{
				//if (i < 116)
				//	continue;

				report +=
					std::to_wstring(i * SAMPLE_INTERVAL) +
					L"," +
					std::to_wstring(intensityCurve[i]) +
					L"\n";
			}

			Logger::WriteMessage(report.c_str());
		}


		void Run16BitFadeCurveTest(
			const wchar_t* pName,
			uint32_t decayNumerator,
			uint32_t decayDenominator)
		{
			constexpr size_t SAMPLE_INTERVAL = 1;
			constexpr size_t MAX_FRAMES = 70;
			constexpr size_t c_width = 4;
			constexpr size_t c_height = 4;

			delete m_pBitCanvas16Drift;
			m_pBitCanvas16Drift = nullptr;

			InitCanvas(
				&m_pBitCanvas16Drift,
				16,
				c_width,
				c_height);

			BitCanvas16* pCanvas =
				dynamic_cast<BitCanvas16*>(m_pBitCanvas16Drift);

			Assert::IsNotNull(pCanvas);

			//
			// Grayscale palette.
			//
			SetGrayscalePalette(pCanvas);

			FillCanvas(pCanvas, 255);

			pCanvas->FlipBuffers();

			FillCanvas(pCanvas, 255);

			auto transitionTable =
				CreateAlignedTransitionTable(c_width, c_height);

			std::wstring s =
				std::wstring(pName) +
				L"\n";

			for (size_t frame = 0; frame < MAX_FRAMES; ++frame)
			{
				pCanvas->PrepareForDoDelta();

				pCanvas->DoDelta_cpp_BASELINE_WITH_DECAY(
					(PIXELMAP*)transitionTable.Page(0),
					decayNumerator,
					decayDenominator
				);

				pCanvas->FinalizeDoDelta();

				if ((frame % SAMPLE_INTERVAL) == 0)
				{
					double avgRed = 0.0;
					double avgGreen = 0.0;
					double avgBlue = 0.0;

					// Scan buffer and accumulate channels here.
					double totalRed = 0.0;
					double totalGreen = 0.0;
					double totalBlue = 0.0;

					dword_t width = 0;
					dword_t height = 0;
					dword_t pixelFormat = 0;

					rgb16_t* pPixels =
						static_cast<rgb16_t*>(
							pCanvas->GetPixelMemory(
								&width,
								&height,
								&pixelFormat));

					const size_t pixelCount =
						static_cast<size_t>(width) *
						static_cast<size_t>(height);

					for (size_t i = 0; i < pixelCount; ++i)
					{
						rgb16_t pixel = pPixels[i];

						totalRed += RFromRGB16(pixel);
						totalGreen += GFromRGB16(pixel);
						totalBlue += BFromRGB16(pixel);
					}

					avgRed =
						totalRed / static_cast<double>(pixelCount);

					avgGreen =
						totalGreen / static_cast<double>(pixelCount);

					avgBlue =
						totalBlue / static_cast<double>(pixelCount);

					double avgIntensity =
						((avgRed / 31.0) +
							(avgGreen / 63.0) +
							(avgBlue / 31.0)) / 3.0;

					s +=
						std::to_wstring(frame) +
						L"," +
						std::to_wstring(avgRed) +
						L"," +
						std::to_wstring(avgGreen) +
						L"," +
						std::to_wstring(avgBlue) +
						L"," +
						std::to_wstring(avgIntensity) +
						L"\n";
				}

				pCanvas->FlipBuffers();
			}

			Logger::WriteMessage(s.c_str());
		}

		//TEST_METHOD(TestBitCanvas16FadeCurve_7)
		//{
		//	Run16BitFadeCurveTest(
		//		L"16-bit fade curve (7/8)",
		//		7,
		//		8);
		//}

		//TEST_METHOD(TestBitCanvas16FadeCurve_13)
		//{
		//	Run16BitFadeCurveTest(
		//		L"16-bit fade curve (13/14)",
		//		13,
		//		14);
		//}

		TEST_METHOD(TestBitCanvas16FadeCurve_14)
		{
			Run16BitFadeCurveTest(
				L"16-bit fade curve (14/15)",
				14,
				15);
		}

		TEST_METHOD(TestBitCanvas16FadeCurve_15)
		{
			Run16BitFadeCurveTest(
				L"16-bit fade curve (15/16)",
				15,
				16);
		}

		TEST_METHOD(TestBitCanvas16FadeCurve_31)
		{
			Run16BitFadeCurveTest(
				L"16-bit fade curve (31/32)",
				31,
				32);
		}

		// No difference between 63 through 1023, so no benefit from higher values.
		TEST_METHOD(TestBitCanvas16FadeCurve_63)
		{
			Run16BitFadeCurveTest(
				L"16-bit fade curve (63/64)",
				63,
				64);
		}

		//TEST_METHOD(TestBitCanvas16FadeCurve_127)
		//{
		//	Run16BitFadeCurveTest(
		//		L"16-bit fade curve (127/128)",
		//		127,
		//		128);
		//}

		//TEST_METHOD(TestBitCanvas16FadeCurve_255)
		//{
		//	Run16BitFadeCurveTest(
		//		L"16-bit fade curve (255/256)",
		//		255,
		//		256);
		//}

		//TEST_METHOD(TestBitCanvas16FadeCurve_511)
		//{
		//	Run16BitFadeCurveTest(
		//		L"16-bit fade curve (511/512)",
		//		511,
		//		512);
		//}

		TEST_METHOD(TestBitCanvas16FadeCurve_1023)
		{
			Run16BitFadeCurveTest(
				L"16-bit fade curve (1023/1024)",
				1023,
				1024);
		}

		// This one just gets stuck on full WHITE and never reduces the intensity
		//TEST_METHOD(TestBitCanvas16FadeCurve_NoDecay)
		//{
		//	Run16BitFadeCurveTest(
		//		L"16-bit fade curve (NoDecay)",
		//		1,
		//		1);
		//}

		TEST_METHOD(TestBitCanvas16FadeCurve_OneDecay)
		{
			Run16BitFadeCurveTest(
				L"16-bit fade curve (OneDecay)",
				1,
				0);
		}

		TEST_METHOD(TestBitCanvas16FadeCurve_GreenshiftCorrection)
		{
			Run16BitFadeCurveTest(
				L"16-bit fade curve (GreenshiftCorrection)",
				0,
				0);
		}


		void CompareCanvases8(size_t frame, const wchar_t* pszTestName, BitCanvas* pBaselineCanvas, BitCanvas* pOptimizedCanvas)
		{
			dword_t width1 = 0;
			dword_t height1 = 0;
			dword_t pixelFormat1 = 0;

			dword_t width2 = 0;
			dword_t height2 = 0;
			dword_t pixelFormat2 = 0;

			auto* pBaselinePixels =
				static_cast<byte_t*>(
					pBaselineCanvas->GetPixelMemory(
						&width1,
						&height1,
						&pixelFormat1));

			auto* pOptimizedPixels =
				static_cast<byte_t*>(
					pOptimizedCanvas->GetPixelMemory(
						&width2,
						&height2,
						&pixelFormat2));

			const size_t pixelCount =
				static_cast<size_t>(width1) *
				static_cast<size_t>(height1);

			for (size_t i = 0; i < pixelCount; ++i)
			{
				if (pBaselinePixels[i] != pOptimizedPixels[i])
				{
					std::wstring s = std::format(
						L"Test {0} Frame {1}, Pixel {2}: baseline={3}, optimized={4}", pszTestName, frame, i, pBaselinePixels[i], pOptimizedPixels[i]);

					Assert::Fail(s.c_str());
				}
			}
		}

		void CompareCanvases16(size_t frame, const wchar_t* pszTestName, BitCanvas* pBaselineCanvas, BitCanvas* pOptimizedCanvas)
		{
			dword_t width1 = 0;
			dword_t height1 = 0;
			dword_t pixelFormat1 = 0;

			dword_t width2 = 0;
			dword_t height2 = 0;
			dword_t pixelFormat2 = 0;

			auto* pBaselinePixels =
				static_cast<rgb16_t*>(
					pBaselineCanvas->GetPixelMemory(
						&width1,
						&height1,
						&pixelFormat1));

			auto* pOptimizedPixels =
				static_cast<rgb16_t*>(
					pOptimizedCanvas->GetPixelMemory(
						&width2,
						&height2,
						&pixelFormat2));

			const size_t pixelCount =
				static_cast<size_t>(width1) *
				static_cast<size_t>(height1);

			for (size_t i = 0; i < pixelCount; ++i)
			{
				if (pBaselinePixels[i] != pOptimizedPixels[i])
				{
					std::wstring s = std::format(
						L"Test {0} Frame {1}, Pixel {2}: baseline={3}, optimized={4}", pszTestName, frame, i, pBaselinePixels[i], pOptimizedPixels[i]);

					Assert::Fail(s.c_str());
				}
			}
		}

		void CompareCanvases32(size_t frame, const wchar_t* pszTestName, BitCanvas* pBaselineCanvas, BitCanvas* pOptimizedCanvas)
		{
			dword_t width1 = 0;
			dword_t height1 = 0;
			dword_t pixelFormat1 = 0;

			dword_t width2 = 0;
			dword_t height2 = 0;
			dword_t pixelFormat2 = 0;

			auto* pBaselinePixels =
				static_cast<rgb32_t*>(
					pBaselineCanvas->GetPixelMemory(
						&width1,
						&height1,
						&pixelFormat1));

			auto* pOptimizedPixels =
				static_cast<rgb32_t*>(
					pOptimizedCanvas->GetPixelMemory(
						&width2,
						&height2,
						&pixelFormat2));

			const size_t pixelCount =
				static_cast<size_t>(width1) *
				static_cast<size_t>(height1);

			for (size_t i = 0; i < pixelCount; ++i)
			{
				if (pBaselinePixels[i] != pOptimizedPixels[i])
				{
					std::wstring s = std::format(
						L"Test {0} Frame {1}, Pixel {2}: baseline={3}, optimized={4}", pszTestName, frame, i, pBaselinePixels[i], pOptimizedPixels[i]);

					Assert::Fail(s.c_str());
				}
			}
		}

		void VerifyEquivalence8(
			const wchar_t* pszTestName,
			PaletteInitializer pfnPalette,
			DoDeltaMethod8 pfnBaseline,
			DoDeltaMethod8 pfnOptimized,
			bool solidWhite = false)
		{
			constexpr size_t c_width = 32;
			constexpr size_t c_height = 32;
			constexpr size_t c_frames = 1000;

			BitCanvas* pBaselineCanvas = nullptr;
			BitCanvas* pOptimizedCanvas = nullptr;

			InitCanvas(&pBaselineCanvas, 8, c_width, c_height);
			InitCanvas(&pOptimizedCanvas, 8, c_width, c_height);

			pfnPalette(pBaselineCanvas);
			pfnPalette(pOptimizedCanvas);

			//
			// Fill both canvases identically.
			//
			MTRand rng(12345);

			for (size_t y = 0; y < c_height; ++y)
			{
				for (size_t x = 0; x < c_width; ++x)
				{
					byte_t iColor = solidWhite ? 255 : static_cast<byte_t>(rng.randInt(255));

					pBaselineCanvas->PutPixel(
						static_cast<long>(x),
						static_cast<long>(y),
						iColor);

					pOptimizedCanvas->PutPixel(
						static_cast<long>(x),
						static_cast<long>(y),
						iColor);
				}
			}

			pBaselineCanvas->FlipBuffers();
			pOptimizedCanvas->FlipBuffers();

			ContiguousAlignedMemory transitionTable =
				CreateAlignedTransitionTable(c_width, c_height);

			for (size_t frame = 0; frame < c_frames; ++frame)
			{
				pBaselineCanvas->PrepareForDoDelta();
				(static_cast<BitCanvas8*>(pBaselineCanvas)
					->*pfnBaseline)(
						(PIXELMAP*)transitionTable.Page(0));
				pBaselineCanvas->FinalizeDoDelta();

				pOptimizedCanvas->PrepareForDoDelta();
				(static_cast<BitCanvas8*>(pOptimizedCanvas)
					->*pfnOptimized)(
						(PIXELMAP*)transitionTable.Page(0));
				pOptimizedCanvas->FinalizeDoDelta();

				CompareCanvases8(
					frame,
					pszTestName,
					pBaselineCanvas,
					pOptimizedCanvas);

				pBaselineCanvas->FlipBuffers();
				pOptimizedCanvas->FlipBuffers();
			}

			delete pBaselineCanvas;
			delete pOptimizedCanvas;
		}

		void VerifyEquivalence16(
			const wchar_t* pszTestName,
			PaletteInitializer pfnPalette,
			DoDeltaMethod16 pfnBaseline,
			DoDeltaMethod16 pfnOptimized,
			bool solidWhite = false)
		{
			constexpr size_t c_width = 32;
			constexpr size_t c_height = 32;
			constexpr size_t c_frames = 1000;

			BitCanvas* pBaselineCanvas = nullptr;
			BitCanvas* pOptimizedCanvas = nullptr;

			InitCanvas(&pBaselineCanvas, 16, c_width, c_height);
			InitCanvas(&pOptimizedCanvas, 16, c_width, c_height);

			pfnPalette(pBaselineCanvas);
			pfnPalette(pOptimizedCanvas);

			//
			// Fill both canvases identically.
			//
			MTRand rng(12345);

			for (size_t y = 0; y < c_height; ++y)
			{
				for (size_t x = 0; x < c_width; ++x)
				{
					byte_t iColor = solidWhite ? 255 : static_cast<byte_t>(rng.randInt(255));

					pBaselineCanvas->PutPixel(
						static_cast<long>(x),
						static_cast<long>(y),
						iColor);

					pOptimizedCanvas->PutPixel(
						static_cast<long>(x),
						static_cast<long>(y),
						iColor);
				}
			}

			pBaselineCanvas->FlipBuffers();
			pOptimizedCanvas->FlipBuffers();

			ContiguousAlignedMemory transitionTable =
				CreateAlignedTransitionTable(c_width, c_height);

			for (size_t frame = 0; frame < c_frames; ++frame)
			{
				pBaselineCanvas->PrepareForDoDelta();
				(static_cast<BitCanvas16*>(pBaselineCanvas)
					->*pfnBaseline)(
						(PIXELMAP*)transitionTable.Page(0));
				pBaselineCanvas->FinalizeDoDelta();

				pOptimizedCanvas->PrepareForDoDelta();
				(static_cast<BitCanvas16*>(pOptimizedCanvas)
					->*pfnOptimized)(
						(PIXELMAP*)transitionTable.Page(0));
				pOptimizedCanvas->FinalizeDoDelta();

				CompareCanvases16(
					frame,
					pszTestName,
					pBaselineCanvas,
					pOptimizedCanvas);

				pBaselineCanvas->FlipBuffers();
				pOptimizedCanvas->FlipBuffers();
			}

			delete pBaselineCanvas;
			delete pOptimizedCanvas;
		}

		void VerifyEquivalence32(
			const wchar_t* pszTestName,
			PaletteInitializer pfnPalette,
			DoDeltaMethod32 pfnBaseline,
			DoDeltaMethod32 pfnOptimized,
			bool solidWhite = false)
		{
			constexpr size_t c_width = 32;
			constexpr size_t c_height = 32;
			constexpr size_t c_frames = 1000;

			BitCanvas* pBaselineCanvas = nullptr;
			BitCanvas* pOptimizedCanvas = nullptr;

			InitCanvas(&pBaselineCanvas, 32, c_width, c_height);
			InitCanvas(&pOptimizedCanvas, 32, c_width, c_height);

			pfnPalette(pBaselineCanvas);
			pfnPalette(pOptimizedCanvas);

			//
			// Fill both canvases identically.
			//
			MTRand rng(12345);

			for (size_t y = 0; y < c_height; ++y)
			{
				for (size_t x = 0; x < c_width; ++x)
				{
					byte_t iColor = solidWhite ? 255 : static_cast<byte_t>(rng.randInt(255));

					pBaselineCanvas->PutPixel(
						static_cast<long>(x),
						static_cast<long>(y),
						iColor);

					pOptimizedCanvas->PutPixel(
						static_cast<long>(x),
						static_cast<long>(y),
						iColor);
				}
			}

			pBaselineCanvas->FlipBuffers();
			pOptimizedCanvas->FlipBuffers();

			ContiguousAlignedMemory transitionTable =
				CreateAlignedTransitionTable(c_width, c_height);

			for (size_t frame = 0; frame < c_frames; ++frame)
			{
				pBaselineCanvas->PrepareForDoDelta();
				(static_cast<BitCanvas32*>(pBaselineCanvas)
					->*pfnBaseline)(
						(PIXELMAP*)transitionTable.Page(0));
				pBaselineCanvas->FinalizeDoDelta();

				pOptimizedCanvas->PrepareForDoDelta();
				(static_cast<BitCanvas32*>(pOptimizedCanvas)
					->*pfnOptimized)(
						(PIXELMAP*)transitionTable.Page(0));
				pOptimizedCanvas->FinalizeDoDelta();

				CompareCanvases32(
					frame,
					pszTestName,
					pBaselineCanvas,
					pOptimizedCanvas);

				pBaselineCanvas->FlipBuffers();
				pOptimizedCanvas->FlipBuffers();
			}

			delete pBaselineCanvas;
			delete pOptimizedCanvas;
		}

		/************************************
		* VERIFY 8 BIT!
		* Only need to test grayscale palettes, since we're only averaging intensity values, NOT the underlying colors in 8bit
		*/
		TEST_METHOD(TestBitCanvas8_cpp_Optimized_Grayscale)
		{
			VerifyEquivalence8(
				L"Optimized Grayscale",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_BASELINE,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED);
		}

		TEST_METHOD(TestBitCanvas8_SSE2_Exp100_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100_BASELINE,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE2_Exp100_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100_BASELINE);
		}

		// No validation tests for DoDelta_SSE2_experiment100a, as it intentionally uses an Approximation: Exp100a_SSE2_MathKernel_NoCorrection16

		TEST_METHOD(TestBitCanvas8_SSE2_Exp100b_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100b,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE2_Exp100b_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100b);
		}

		TEST_METHOD(TestBitCanvas8_SSE2_Exp100c_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100c,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE2_Exp100c_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100c);
		}

		TEST_METHOD(TestBitCanvas8_SSE2_Exp100d_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100d,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE2_Exp100d_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment100d);
		}

		TEST_METHOD(TestBitCanvas8_SSE41_Exp100f_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE41_experiment100f,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE41_Exp100f_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE41_experiment100f);
		}

		TEST_METHOD(TestBitCanvas8_SSE2_Exp101a_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment101a,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE2_Exp101a_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment101a);
		}

		TEST_METHOD(TestBitCanvas8_SSE2_Exp102a_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSSE3_experiment102a,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE2_Exp102a_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSSE3_experiment102a);
		}

		TEST_METHOD(TestBitCanvas8_SSE2_Exp102b_White)
		{
			VerifyEquivalence8(
				L"SSE2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment102b,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_SSE2_Exp102b_Varied)
		{
			VerifyEquivalence8(
				L"SSE2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_SSE2_experiment102b);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp103a_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103a,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp103a_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103a);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp103b_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103b,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp103b_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103b);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp103c_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103c,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp103c_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103c);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp103d_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103d,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp103d_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103d);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp103e_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103e,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp103e_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103e);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp103f_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103f,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp103f_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103f);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp103g_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103g,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp103g_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment103g);
		}

		TEST_METHOD(TestBitCanvas8_AVX512_Exp104a_White)
		{
			VerifyEquivalence8(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104a,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX512_Exp104a_Varied)
		{
			VerifyEquivalence8(
				L"AVX512 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104a);
		}

		TEST_METHOD(TestBitCanvas8_AVX512_Exp104b_White)
		{
			VerifyEquivalence8(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104b,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX512_Exp104b_Varied)
		{
			VerifyEquivalence8(
				L"AVX512 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104b);
		}

		TEST_METHOD(TestBitCanvas8_AVX512_Exp104c_White)
		{
			VerifyEquivalence8(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104c,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX512_Exp104c_Varied)
		{
			VerifyEquivalence8(
				L"AVX512 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104c);
		}

		TEST_METHOD(TestBitCanvas8_AVX512_Exp104d_White)
		{
			VerifyEquivalence8(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104d,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX512_Exp104d_Varied)
		{
			VerifyEquivalence8(
				L"AVX512 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104d);
		}

		TEST_METHOD(TestBitCanvas8_AVX512_Exp104e_White)
		{
			VerifyEquivalence8(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104e,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX512_Exp104e_Varied)
		{
			VerifyEquivalence8(
				L"AVX512 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX512_experiment104e);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp106a_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106a,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp106a_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106a);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp106b_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106b,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp106b_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106b);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp106c_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106c,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp106c_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106c);
		}

		TEST_METHOD(TestBitCanvas8_AVX2_Exp106d_White)
		{
			VerifyEquivalence8(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106d,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas8_AVX2_Exp106d_Varied)
		{
			VerifyEquivalence8(
				L"AVX2 Varied",
				SetGrayscalePalette,
				&BitCanvas8::DoDelta_cpp_OPTIMIZED,
				&BitCanvas8::DoDelta_AVX2_experiment106d);
		}

		/************************************
		 * VERIFY 16 BIT!
		 */

		TEST_METHOD(TestBitCanvas16_NoDecay_Grayscale)
		{
			VerifyEquivalence16(
				L"NoDecay Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_NO_DECAY,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_NO_DECAY);
		}
		TEST_METHOD(TestBitCanvas16_NoDecay_DistinctChannels)
		{
			VerifyEquivalence16(
				L"NoDecay DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_NO_DECAY,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_NO_DECAY);
		}
		TEST_METHOD(TestBitCanvas16_NoDecay_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"NoDecay PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_NO_DECAY,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_NO_DECAY);
		}
		TEST_METHOD(TestBitCanvas16_NoDecay_BitBoundary)
		{
			VerifyEquivalence16(
				L"NoDecay BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_NO_DECAY,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_NO_DECAY);
		}


		TEST_METHOD(TestBitCanvas16_Decay63_Grayscale)
		{
			VerifyEquivalence16(
				L"Decay63 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_WITH_DECAY_63,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63);
		}
		TEST_METHOD(TestBitCanvas16_Decay63_DistinctChannels)
		{
			VerifyEquivalence16(
				L"Decay63 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_WITH_DECAY_63,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63);
		}
		TEST_METHOD(TestBitCanvas16_Decay63_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"Decay63 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_WITH_DECAY_63,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63);
		}
		TEST_METHOD(TestBitCanvas16_Decay63_BitBoundary)
		{
			VerifyEquivalence16(
				L"Decay63 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_BASELINE_WITH_DECAY_63,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63);
		}

		TEST_METHOD(TestBitCanvas16_SSE2_Exp1_Grayscale)
		{
			VerifyEquivalence16(
				L"SSE2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment1);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp1_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSE2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment1);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp1_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSE2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment1);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp1_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSE2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment1);
		}

		TEST_METHOD(TestBitCanvas16_SSE2_Exp2_Grayscale)
		{
			VerifyEquivalence16(
				L"SSE2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment2);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp2_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSE2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment2);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp2_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSE2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment2);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp2_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSE2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment2);
		}


		TEST_METHOD(TestBitCanvas16_SSE2_Exp4_Grayscale)
		{
			VerifyEquivalence16(
				L"SSE2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment4);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp4_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSE2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment4);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp4_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSE2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment4);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp4_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSE2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment4);
		}


		TEST_METHOD(TestBitCanvas16_SSE41_Exp5_Grayscale)
		{
			VerifyEquivalence16(
				L"SSE41 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp5_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSE41 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp5_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSE41 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp5_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSE41 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5);
		}


		TEST_METHOD(TestBitCanvas16_SSE2_Exp5b_Grayscale)
		{
			VerifyEquivalence16(
				L"SSE2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment5b);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp5b_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSE2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment5b);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp5b_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSE2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment5b);
		}
		TEST_METHOD(TestBitCanvas16_SSE2_Exp5b_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSE2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE2_experiment5b);
		}


		TEST_METHOD(TestBitCanvas16_SSE41_Exp5c_Grayscale)
		{
			VerifyEquivalence16(
				L"SSE41 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5c);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp5c_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSE41 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5c);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp5c_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSE41 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5c);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp5c_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSE41 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment5c);
		}


		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Mask_White)
		{
			VerifyEquivalence16(
				L"SSSE3 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Mask,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Mask_Grayscale)
		{
			VerifyEquivalence16(
				L"SSSE3 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Mask);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Mask_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSSE3 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Mask);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Mask_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSSE3 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Mask);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Mask_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSSE3 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Mask);
		}


		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Shift_White)
		{
			VerifyEquivalence16(
				L"SSSE3 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Shift,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Shift_Grayscale)
		{
			VerifyEquivalence16(
				L"SSSE3 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Shift);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Shift_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSSE3 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Shift);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Shift_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSSE3 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Shift);
		}
		TEST_METHOD(TestBitCanvas16_SSSE3_Exp5d_Shift_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSSE3 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment5d_Shift);
		}


		TEST_METHOD(TestBitCanvas16_SSE41_Exp6_Grayscale)
		{
			VerifyEquivalence16(
				L"SSE41 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment6);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp6_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSE41 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment6);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp6_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"SSE41 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment6);
		}
		TEST_METHOD(TestBitCanvas16_SSE41_Exp6_BitBoundary)
		{
			VerifyEquivalence16(
				L"SSE41 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSE41_experiment6);
		}


		TEST_METHOD(TestBitCanvas16_SSSE3_Exp6b_Mask_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSSE3 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment6b_Mask);
		}

		TEST_METHOD(TestBitCanvas16_SSSE3_Exp6b_Shift_DistinctChannels)
		{
			VerifyEquivalence16(
				L"SSSE3 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_SSSE3_experiment6b_Shift);
		}


		TEST_METHOD(TestBitCanvas16_AVX2_Exp7a_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7a);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7a_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7a);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7a_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7a);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7a_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7a);
		}


		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bA_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bA);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bA_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bA);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bA_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bA);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bA_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bA);
		}

		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bB1_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB1);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bB1_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB1);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7b_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB1);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7b_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB1);
		}

		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bB2_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB2);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bB2_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB2);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bB2_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB2);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7bB2_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7bB2);
		}


		TEST_METHOD(TestBitCanvas16_AVX2_Exp7c_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7c);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7c_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7c);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7c_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7c);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7c_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7c);
		}


		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Mask_White)
		{
			VerifyEquivalence16(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Mask,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Mask_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Mask);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Mask_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Mask);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Mask_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Mask);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Mask_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Mask);
		}


		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Shift_White)
		{
			VerifyEquivalence16(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Shift,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Shift_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Shift);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Shift_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Shift);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Shift_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Shift);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp7d_Shift_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment7d_Shift);
		}

		TEST_METHOD(TestBitCanvas16_AVX2_Exp8a_White)
		{
			VerifyEquivalence16(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8a,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8a_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8a);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8a_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8a);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8a_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8a);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8a_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8a);
		}

		TEST_METHOD(TestBitCanvas16_AVX2_Exp8b_White)
		{
			VerifyEquivalence16(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8b,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8b_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8b);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8b_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8b);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8b_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8b);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8b_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8b);
		}

		TEST_METHOD(TestBitCanvas16_AVX2_Exp8c_White)
		{
			VerifyEquivalence16(
				L"AVX2 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8c,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8c_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX2 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8c);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8c_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX2 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8c);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8c_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX2 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8c);
		}
		TEST_METHOD(TestBitCanvas16_AVX2_Exp8c_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX2 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX2_experiment8c);
		}

		TEST_METHOD(TestBitCanvas16_AVX512_Exp10a_White)
		{
			VerifyEquivalence16(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment10a,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp10a_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX512 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment10a);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp10a_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX512 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment10a);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp10a_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX512 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment10a);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp10a_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX512 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment10a);
		}

		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Mask_White)
		{
			VerifyEquivalence16(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Mask,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Mask_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX512 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Mask);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Mask_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX512 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Mask);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Mask_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX512 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Mask);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Mask_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX512 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Mask);
		}

		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Shift_White)
		{
			VerifyEquivalence16(
				L"AVX512 White",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Shift,
				true /*white*/);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Shift_Grayscale)
		{
			VerifyEquivalence16(
				L"AVX512 Grayscale",
				SetGrayscalePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Shift);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Shift_DistinctChannels)
		{
			VerifyEquivalence16(
				L"AVX512 DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Shift);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Shift_PrimaryColorCycle)
		{
			VerifyEquivalence16(
				L"AVX512 PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Shift);
		}
		TEST_METHOD(TestBitCanvas16_AVX512_Exp11a_Shift_BitBoundary)
		{
			VerifyEquivalence16(
				L"AVX512 BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas16::DoDelta_cpp_OPTIMIZED_WITH_DECAY_63,
				&BitCanvas16::DoDelta_AVX512_experiment11a_Shift);
		}


		__m128i RunKernel(
			MathKernel128_2 kernel,
			size_t index,
			const __m128i* src12,
			const __m128i* src34,
			const __m128i*,
			const __m128i*)
		{
			return kernel(src12[index], src34[index]);
		}

		__m128i RunKernel(
			MathKernel128_4 kernel,
			size_t index,
			const __m128i* src12,
			const __m128i* src34,
			const __m128i* src56,
			const __m128i* src78)
		{
			return kernel(
				src12[index],
				src34[index],
				src56[index],
				src78[index]);
		}

		__m256i RunKernel256(
			MathKernel256_2 kernel,
			size_t index,
			const __m256i* src12,
			const __m256i* src34,
			const __m256i*,
			const __m256i*)
		{
			return kernel(src12[index], src34[index]);
		}

		__m256i RunKernel256(
			MathKernel256_4 kernel,
			size_t index,
			const __m256i* src12,
			const __m256i* src34,
			const __m256i* src56,
			const __m256i* src78)
		{
			return kernel(
				src12[index],
				src34[index],
				src56[index],
				src78[index]);
		}


		template<typename KernelA, typename KernelB>
		void BenchmarkMathKernels128(
			const char* nameA,
			KernelA kernelA,
			const char* nameB,
			KernelB kernelB)
		{
			constexpr size_t kInputCount = 4096;
#if GS_LONG_BENCHMARKS
			constexpr size_t kIterations = 4000000000ULL;
#else
			constexpr size_t kIterations = 1000000ULL;
#endif

			alignas(16) __m128i src12[kInputCount];
			alignas(16) __m128i src34[kInputCount];
			alignas(16) __m128i src56[kInputCount];
			alignas(16) __m128i src78[kInputCount];

			MTRand rng(12345);
			for (size_t i = 0; i < kInputCount; ++i)
			{
				src12[i] = _mm_set1_epi32(rng.randInt());
				src34[i] = _mm_set1_epi32(rng.randInt());
				src56[i] = _mm_set1_epi32(rng.randInt());
				src78[i] = _mm_set1_epi32(rng.randInt());
			}

			__m128i accumulator = _mm_setzero_si128();

			auto benchmark = [&](auto kernel)
				{
					timer.Start();

					for (size_t i = 0; i < kIterations; ++i)
					{
						const size_t index = i & (kInputCount - 1);
						const __m128i result = RunKernel(
							kernel, index, src12, src34, src56, src78);
						accumulator = _mm_add_epi16(accumulator, result);
					}

					timer.Stop();
					return timer.StoppedMilliseconds();
				};

			const value_t timeA = benchmark(kernelA);
			const value_t timeB = benchmark(kernelB);

			union
			{
				__m128i pixel128;
				dword_t pixel32;
			} sink;

			_mm_store_si128(&sink.pixel128, accumulator);

			const std::string message = std::format(
				"{}: {} ms, {}: {} ms\n",
				nameA, timeA, nameB, timeB);

			Logger::WriteMessage(message.c_str());

			Assert::AreNotEqual(0u, sink.pixel32, L"Prevent optimization");
		}

		template<typename KernelA, typename KernelB>
		void BenchmarkMathKernels256(
			const char* nameA,
			KernelA kernelA,
			const char* nameB,
			KernelB kernelB)
		{
			constexpr size_t kInputCount = 4096;
#if GS_LONG_BENCHMARKS
			constexpr size_t kIterations = 4000000000ULL;
#else
			constexpr size_t kIterations = 1000000ULL;
#endif

			alignas(32) __m256i src12[kInputCount];
			alignas(32) __m256i src34[kInputCount];
			alignas(32) __m256i src56[kInputCount];
			alignas(32) __m256i src78[kInputCount];

			MTRand rng(12345);
			for (size_t i = 0; i < kInputCount; ++i)
			{
				src12[i] = _mm256_set1_epi32(rng.randInt());
				src34[i] = _mm256_set1_epi32(rng.randInt());
				src56[i] = _mm256_set1_epi32(rng.randInt());
				src78[i] = _mm256_set1_epi32(rng.randInt());
			}

			__m256i accumulator = _mm256_setzero_si256();

			auto benchmark = [&](auto kernel)
				{
					timer.Start();

					for (size_t i = 0; i < kIterations; ++i)
					{
						const size_t index = i & (kInputCount - 1);
						const __m256i result = RunKernel256(
							kernel, index, src12, src34, src56, src78);
						accumulator = _mm256_add_epi16(accumulator, result);
					}

					timer.Stop();
					return timer.StoppedMilliseconds();
				};

			const value_t timeA = benchmark(kernelA);
			const value_t timeB = benchmark(kernelB);

			union
			{
				__m256i pixel256;
				dword_t pixel32;
			} sink;

			_mm256_store_si256(&sink.pixel256, accumulator);

			const std::string message = std::format(
				"{}: {} ms, {}: {} ms\n",
				nameA, timeA, nameB, timeB);

			Logger::WriteMessage(message.c_str());

			Assert::AreNotEqual(0u, sink.pixel32, L"Prevent optimization");
		}


		TEST_METHOD(KernelMathBenchmark128_16bit_Trad_v_Packed)
		{
			BenchmarkMathKernels128(
				"Exp2a_Traditional",
				Exp2a_SSE2_TraditionalMathKernel128,
				"Exp5a_PackedDomain",
				Exp5a_SSE41_PackedDomainMathKernel64);
		}

		TEST_METHOD(KernelMathBenchmark128_16bit_Mask_v_Shift)
		{
			BenchmarkMathKernels128(
				"Exp5d_Shift",
				Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Shift,
				"Exp5d_Mask",
				Exp5d_SSSE3_AdaptedPackedDomainMathKernel64_Mask);
		}

		TEST_METHOD(KernelMathBenchmark128_8bit_Trad_v_TradB)
		{
			BenchmarkMathKernels128(
				"Exp100_Wide32",
				Exp100_SSE2_TraditionalMathKernel_BASELINE_Wide32,
				"Exp100b_Trad",
				Exp100b_SSE2_TraditionalMathKernel_WithCorrection16);
		}

		TEST_METHOD(KernelMathBenchmark128_8bit_TradB_v_Packed)
		{
			BenchmarkMathKernels128(
				"Exp100b_Trad",
				Exp100b_SSE2_TraditionalMathKernel_WithCorrection16,
				"Exp101a_PackedPair",
				Exp101a_SSE2_PackedPairMathKernel);
		}

		TEST_METHOD(KernelMathBenchmark128_8bit_Wide32Multiply_v_FastDecay8)
		{
			BenchmarkMathKernels128(
				"Exp100_Wide32",
				Exp100_SSE2_TraditionalMathKernel_BASELINE_Wide32,
				"Exp100_FastDecay8",
				Exp100_SSE2_TraditionalMathKernel_BASELINE_Wide32_FastDecay8);
		}

		TEST_METHOD(KernelMathBenchmark128_8bit_Trad16Multiply_v_FastDecay8Exact)
		{
			BenchmarkMathKernels128(
				"Exp100_Trad16Bad",
				Exp100_SSE2_TraditionalMathKernel_BAD_OVERFLOWS_16bitLanes,
				"Exp100b_Trad16_FastDecay8_Exact",
				Exp100b_SSE2_TraditionalMathKernel_WithCorrection16);
		}

		TEST_METHOD(KernelMathBenchmark128_8bit_Trad16Multiply_v_FastDecay8Approx)
		{
			BenchmarkMathKernels128(
				"Exp100_Trad16Bad",
				Exp100_SSE2_TraditionalMathKernel_BAD_OVERFLOWS_16bitLanes,
				"Exp100b_Trad16_FastDecay8_Approx",
				Exp100a_SSE2_TraditionalMathKernel_NoCorrection16);
		}

		TEST_METHOD(KernelMathBenchmark128_8bit_Trad16Multiply_v_PackedPairMultiply)
		{
			BenchmarkMathKernels128(
				"Exp100d_Trad16Multiply",
				Exp100d_SSE2_TraditionalMathKernel_Multiply16,
				"Exp102b_PackedPair_Multiply16",
				Exp102b_SSE2_PackedPairMathKernel);
		}

		/************************************
		* VERIFY 32 BIT!
		*/

		TEST_METHOD(TestBitCanvas32_MMX_Intrinsics_Grayscale)
		{
			VerifyEquivalence32(
				L"MMX_Intrinsics Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_MMX_Intrinsics); // Decay 63
		}
		TEST_METHOD(TestBitCanvas32_MMX_Intrinsics_DistinctChannels)
		{
			VerifyEquivalence32(
				L"MMX_Intrinsics DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_MMX_Intrinsics); // Decay 63
		}
		TEST_METHOD(TestBitCanvas32_MMX_Intrinsics_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"MMX_Intrinsics PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_MMX_Intrinsics); // Decay 63
		}
		TEST_METHOD(TestBitCanvas32_MMX_Intrinsics_BitBoundary)
		{
			VerifyEquivalence32(
				L"MMX_Intrinsics BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_MMX_Intrinsics); // Decay 63
		}

		//TEST_METHOD(TestBitCanvas32_SSE2_Exp0ai_White)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_Int White",
		//		SetGrayscalePalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
		//		&BitCanvas32::DoDelta_SSE2_experiment0ai_FIXED, // Decay 63
		//		true /*solidWhite*/);
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_Exp0ai_Grayscale)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_Int Grayscale",
		//		SetGrayscalePalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
		//		&BitCanvas32::DoDelta_SSE2_experiment0ai_FIXED); // Decay 63
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_Exp0ai_DistinctChannels)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_Int DistinctChannels",
		//		SetDistinctChannelPalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
		//		&BitCanvas32::DoDelta_SSE2_experiment0ai_FIXED); // Decay 63
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_Exp0ai_PrimaryColorCycle)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_Int PrimaryColorCycle",
		//		SetPrimaryColorCyclePalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
		//		&BitCanvas32::DoDelta_SSE2_experiment0ai_FIXED); // Decay 63
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_Exp0ai_BitBoundary)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_Int BitBoundary",
		//		SetBitBoundaryPalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
		//		&BitCanvas32::DoDelta_SSE2_experiment0ai_FIXED); // Decay 63
		//}

		TEST_METHOD(TestBitCanvas32_SSE2_Exp0h_Intrinsics_White)
		{
			VerifyEquivalence32(
				L"SSE2_Int White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_SSE2_experiment0human_Intrinsics_FIXED, // Decay 63
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0h_Intrinsics_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_Int Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_SSE2_experiment0human_Intrinsics_FIXED); // Decay 63
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0h_Intrinsics_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_Int DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_SSE2_experiment0human_Intrinsics_FIXED); // Decay 63
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0h_Intrinsics_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_Int PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_SSE2_experiment0human_Intrinsics_FIXED); // Decay 63
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0h_Intrinsics_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_Int BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly, // Decay 63
				&BitCanvas32::DoDelta_SSE2_experiment0human_Intrinsics_FIXED); // Decay 63
		}

		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human2_White)
		{
			VerifyEquivalence32(
				L"SSE2_Int White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human2,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human2_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_Int Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human2);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human2_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_Int DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human2);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human2_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_Int PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human2);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human2_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_Int BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human2);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human3_White)
		{
			VerifyEquivalence32(
				L"SSE2_Int White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human3,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human3_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_Int Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human3);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human3_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_Int DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human3);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human3_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_Int PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human3);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_Exp0human3_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_Int BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment0human3);
		}


		//TEST_METHOD(TestBitCanvas32_SSE2_experiment200a_BASELINE_White)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_exp White",
		//		SetGrayscalePalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly,
		//		&BitCanvas32::DoDelta_SSE2_experiment200a_BASELINE,
		//		true /*solidWhite*/);
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_experiment200a_BASELINE_Grayscale)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_exp Grayscale",
		//		SetGrayscalePalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly,
		//		&BitCanvas32::DoDelta_SSE2_experiment200a_BASELINE);
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_experiment200a_BASELINE_DistinctChannels)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_exp DistinctChannels",
		//		SetDistinctChannelPalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly,
		//		&BitCanvas32::DoDelta_SSE2_experiment200a_BASELINE);
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_experiment200a_BASELINE_PrimaryColorCycle)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_exp PrimaryColorCycle",
		//		SetPrimaryColorCyclePalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly,
		//		&BitCanvas32::DoDelta_SSE2_experiment200a_BASELINE);
		//}
		//TEST_METHOD(TestBitCanvas32_SSE2_experiment200a_BASELINE_BitBoundary)
		//{
		//	VerifyEquivalence32(
		//		L"SSE2_exp BitBoundary",
		//		SetBitBoundaryPalette,
		//		&BitCanvas32::DoDelta_MMX_Assembly,
		//		&BitCanvas32::DoDelta_SSE2_experiment200a_BASELINE);
		//}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment201a_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201a_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201a_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201a);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment201b_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201b_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201b);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201b);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201b);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment201b_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment201b);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment202a_BASELINE_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment202a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment202a_BASELINE_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment202a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment202a_BASELINE_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment202a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment202a_BASELINE_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment202a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment202a_BASELINE_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment202a);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203a_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203a_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203a);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203a_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203a);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203b_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203b_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203b);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203b);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203b);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203b_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203b);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203c_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203c,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203c_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203c);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203c_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203c);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203c_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203c);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203c_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203c);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203d_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203d,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203d_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203d);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203d_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203d);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203d_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203d);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203d_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203d);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203e_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203e,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203e_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203e);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203e_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203e);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203e_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203e);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203e_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203e);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_d_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_d,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_d_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_d);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_d_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_d);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_d_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_d);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_d_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_d);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e);
		}

		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_loc_p3_White)
		{
			VerifyEquivalence32(
				L"SSE2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p3,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_loc_p3_Grayscale)
		{
			VerifyEquivalence32(
				L"SSE2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p3);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_loc_p3_DistinctChannels)
		{
			VerifyEquivalence32(
				L"SSE2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p3);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_loc_p3_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"SSE2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p3);
		}
		TEST_METHOD(TestBitCanvas32_SSE2_experiment203f_e_loc_p3_BitBoundary)
		{
			VerifyEquivalence32(
				L"SSE2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_SSE2_experiment203f_e_loc_p3);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment204a_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204a);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204a);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204a);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204a);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment204b_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204b_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204b);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204b);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204b);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204b_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204b);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment204c_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204c,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204c_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204c);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204c_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204c);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204c_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204c);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204c_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204c);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment204d_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204d,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204d_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204d);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204d_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204d);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204d_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204d);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204d_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204d);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment204e_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204e,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204e_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204e);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204e_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204e);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204e_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204e);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment204e_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment204e);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment205a_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment205a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment205a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment205a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment205a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment205a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment205a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment205a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment205a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment205a);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment206a_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206a);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment206b_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206b_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206b_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206b);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment206c_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206c,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206c_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206c);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206c_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206c);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206c_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206c);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment206c_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment206c);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment207a_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207a);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment207b_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207b_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment207b_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment207b);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment208a_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment208a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment208a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment208a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment208a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment208a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment208a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment208a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment208a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment208a);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment209a_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209a);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209a);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209a);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209a);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment209b_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209b_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209b);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209b);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209b);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209b_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209b);
		}

		TEST_METHOD(TestBitCanvas32_AVX2_experiment209cx3_White)
		{
			VerifyEquivalence32(
				L"AVX2_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209cx3,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209cx3_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX2_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209cx3);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209cx3_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX2_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209cx3);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209cx3_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX2_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209cx3);
		}
		TEST_METHOD(TestBitCanvas32_AVX2_experiment209cx3_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX2_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX2_experiment209cx3);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment210a_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210a);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment210b_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210b_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210b_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210b);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment210cx3_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210cx3,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210cx3_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210cx3);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210cx3_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210cx3);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210cx3_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210cx3);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210cx3_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210cx3);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment210d_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210d,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210d_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210d);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210d_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210d);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210d_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210d);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210d_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210d);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment210e_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210e,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210e_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210e);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210e_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210e);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210e_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210e);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210e_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210e);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment210f_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210f,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210f_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210f);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210f_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210f);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210f_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210f);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210f_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210f);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment210g_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210g,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210g_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210g);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210g_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210g);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210g_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210g);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment210g_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment210g);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment211a_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211a,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211a_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211a_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211a_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211a);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211a_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211a);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment211b_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211b,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211b_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211b_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211b_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211b);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211b_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211b);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment211c_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211c,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211c_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211c);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211c_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211c);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211c_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211c);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211c_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211c);
		}

		TEST_METHOD(TestBitCanvas32_AVX512_experiment211d_White)
		{
			VerifyEquivalence32(
				L"AVX512_exp White",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211d,
				true /*solidWhite*/);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211d_Grayscale)
		{
			VerifyEquivalence32(
				L"AVX512_exp Grayscale",
				SetGrayscalePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211d);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211d_DistinctChannels)
		{
			VerifyEquivalence32(
				L"AVX512_exp DistinctChannels",
				SetDistinctChannelPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211d);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211d_PrimaryColorCycle)
		{
			VerifyEquivalence32(
				L"AVX512_exp PrimaryColorCycle",
				SetPrimaryColorCyclePalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211d);
		}
		TEST_METHOD(TestBitCanvas32_AVX512_experiment211d_BitBoundary)
		{
			VerifyEquivalence32(
				L"AVX512_exp BitBoundary",
				SetBitBoundaryPalette,
				&BitCanvas32::DoDelta_MMX_Assembly,
				&BitCanvas32::DoDelta_AVX512_experiment211d);
		}
	};

	BitCanvas* BitCanvasUT::m_pBitCanvas32 = nullptr;
	BitCanvas* BitCanvasUT::m_pBitCanvas16 = nullptr;
	BitCanvas* BitCanvasUT::m_pBitCanvas16Drift = nullptr;
	BitCanvas* BitCanvasUT::m_pBitCanvas8 = nullptr;
	BitCanvas* BitCanvasUT::m_pBitCanvas8BitCurve = nullptr;
}

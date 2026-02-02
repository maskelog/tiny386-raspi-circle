/*
 * tiny386 Circle port - HDMI display via CBcmFrameBuffer
 *
 * Replaces raspi/fb.c (Linux /dev/fb0 framebuffer) with Circle's
 * bare metal framebuffer access. Same blitting logic: 32bpp BGRA
 * from the emulator to the GPU framebuffer with centering.
 */

#include "display.h"
#include <circle/logger.h>
#include <circle/synchronize.h>
#include <string.h>

static const char s_LogFrom[] = "display";

CircleDisplay::CircleDisplay(unsigned nEmuWidth, unsigned nEmuHeight)
	: m_pFrameBuffer(0),
	  m_nEmuWidth(nEmuWidth),
	  m_nEmuHeight(nEmuHeight),
	  m_nScreenWidth(0),
	  m_nScreenHeight(0),
	  m_nScreenPitch(0),
	  m_nScreenDepth(32),
	  m_pScreenBuffer(0),
	  m_nOffsetX(0),
	  m_nOffsetY(0)
{
}

CircleDisplay::~CircleDisplay(void)
{
	delete m_pFrameBuffer;
	m_pFrameBuffer = 0;
}

boolean CircleDisplay::Initialize(void)
{
	/* Request 32bpp framebuffer matching emulator output size.
	 * The GPU may allocate a larger framebuffer depending on
	 * HDMI resolution set in config.txt. */
	m_pFrameBuffer = new CBcmFrameBuffer(m_nEmuWidth, m_nEmuHeight,
					     m_nScreenDepth);
	if (!m_pFrameBuffer->Initialize()) {
		CLogger::Get()->Write(s_LogFrom, LogError,
				      "Failed to initialize framebuffer");
		return FALSE;
	}

	m_nScreenWidth = m_pFrameBuffer->GetWidth();
	m_nScreenHeight = m_pFrameBuffer->GetHeight();
	m_nScreenPitch = m_pFrameBuffer->GetPitch();
	m_nScreenDepth = m_pFrameBuffer->GetDepth();
	m_pScreenBuffer = (u8 *)(uintptr)m_pFrameBuffer->GetBuffer();

	/* center emulator output (same logic as raspi/fb.c:71-76) */
	m_nOffsetX = 0;
	m_nOffsetY = 0;
	if (m_nScreenWidth > m_nEmuWidth)
		m_nOffsetX = (m_nScreenWidth - m_nEmuWidth) / 2;
	if (m_nScreenHeight > m_nEmuHeight)
		m_nOffsetY = (m_nScreenHeight - m_nEmuHeight) / 2;

	/* clear screen to black */
	memset(m_pScreenBuffer, 0,
	       m_nScreenPitch * m_nScreenHeight);

	CLogger::Get()->Write(s_LogFrom, LogNotice,
			      "Display: %ux%u %ubpp pitch=%u "
			      "emu=%ux%u offset=(%d,%d)",
			      m_nScreenWidth, m_nScreenHeight,
			      m_nScreenDepth, m_nScreenPitch,
			      m_nEmuWidth, m_nEmuHeight,
			      m_nOffsetX, m_nOffsetY);

	return TRUE;
}

void CircleDisplay::DebugFill(u32 color)
{
	if (!m_pScreenBuffer || !m_nScreenWidth || !m_nScreenHeight)
		return;

	if (m_nScreenDepth == 32) {
		for (unsigned y = 0; y < m_nScreenHeight; y++) {
			u32 *row = (u32 *)(m_pScreenBuffer + y * m_nScreenPitch);
			for (unsigned x = 0; x < m_nScreenWidth; x++) {
				row[x] = color;
			}
		}
	} else if (m_nScreenDepth == 16) {
		u16 rgb565 =
			(((color >> 16) & 0xFF) >> 3) << 11 |
			(((color >> 8) & 0xFF) >> 2) << 5 |
			(((color >> 0) & 0xFF) >> 3);
		for (unsigned y = 0; y < m_nScreenHeight; y++) {
			u16 *row = (u16 *)(m_pScreenBuffer + y * m_nScreenPitch);
			for (unsigned x = 0; x < m_nScreenWidth; x++) {
				row[x] = rgb565;
			}
		}
	}

	CleanAndInvalidateDataCacheRange(
		(u32)(uintptr)m_pScreenBuffer,
		m_nScreenPitch * m_nScreenHeight);
}

void CircleDisplay::Update(const u8 *pSource, int nSrcWidth, int nSrcHeight)
{
	if (!m_pScreenBuffer || !pSource)
		return;

	int nCopyW = nSrcWidth;
	int nCopyH = nSrcHeight;

	if ((unsigned)nCopyW > m_nScreenWidth)
		nCopyW = m_nScreenWidth;
	if ((unsigned)nCopyH > m_nScreenHeight)
		nCopyH = m_nScreenHeight;

	unsigned nBytesPerPixel = m_nScreenDepth / 8;

	if (m_nScreenDepth == 32) {
		/* 32bpp: direct copy with centering
		 * (same as raspi/fb.c:139-147) */
		for (int y = 0; y < nCopyH; y++) {
			u8 *pDst = m_pScreenBuffer
				    + (y + m_nOffsetY) * m_nScreenPitch
				    + m_nOffsetX * nBytesPerPixel;
			const u8 *pSrc = pSource + y * nSrcWidth * 4;
			memcpy(pDst, pSrc, nCopyW * 4);
		}
		/* DEBUG: blink a pixel at top-left of emu area */
		static u32 s_Toggle = 0;
		u32 *pTopLeft = (u32 *)(m_pScreenBuffer
			+ m_nOffsetY * m_nScreenPitch
			+ m_nOffsetX * nBytesPerPixel);
		pTopLeft[0] = s_Toggle ? 0xFFFF00FF : 0xFF00FF00; /* magenta/green */
		s_Toggle ^= 1;
		/* Ensure framebuffer writes are visible to the GPU */
		CleanAndInvalidateDataCacheRange(
			(u32)(uintptr)m_pScreenBuffer,
			m_nScreenPitch * m_nScreenHeight);
	} else if (m_nScreenDepth == 16) {
		/* 16bpp: convert BGRA -> RGB565
		 * (same as raspi/fb.c:148-165) */
		for (int y = 0; y < nCopyH; y++) {
			u16 *pDst = (u16 *)(m_pScreenBuffer
				    + (y + m_nOffsetY) * m_nScreenPitch
				    + m_nOffsetX * nBytesPerPixel);
			const u8 *pSrc = pSource + y * nSrcWidth * 4;
			for (int x = 0; x < nCopyW; x++) {
				u8 b = pSrc[0];
				u8 g = pSrc[1];
				u8 r = pSrc[2];
				pDst[x] = ((r >> 3) << 11)
					 | ((g >> 2) << 5)
					 | (b >> 3);
				pSrc += 4;
			}
		}
		CleanAndInvalidateDataCacheRange(
			(u32)(uintptr)m_pScreenBuffer,
			m_nScreenPitch * m_nScreenHeight);
	}
}

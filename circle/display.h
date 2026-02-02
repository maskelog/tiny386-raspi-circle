#ifndef CIRCLE_DISPLAY_H
#define CIRCLE_DISPLAY_H

#include <circle/bcmframebuffer.h>
#include <circle/types.h>

class CircleDisplay
{
public:
	CircleDisplay(unsigned nEmuWidth, unsigned nEmuHeight);
	~CircleDisplay(void);

	boolean Initialize(void);
	void DebugFill(u32 color);

	/* Blit emulator framebuffer (32bpp BGRA) to HDMI screen */
	void Update(const u8 *pSource, int nSrcWidth, int nSrcHeight);

	unsigned GetScreenWidth(void) const { return m_nScreenWidth; }
	unsigned GetScreenHeight(void) const { return m_nScreenHeight; }

private:
	CBcmFrameBuffer *m_pFrameBuffer;

	unsigned m_nEmuWidth;
	unsigned m_nEmuHeight;

	unsigned m_nScreenWidth;
	unsigned m_nScreenHeight;
	unsigned m_nScreenPitch;
	unsigned m_nScreenDepth;
	u8 *m_pScreenBuffer;

	/* offset to center emulator output on screen */
	int m_nOffsetX;
	int m_nOffsetY;
};

#endif /* CIRCLE_DISPLAY_H */

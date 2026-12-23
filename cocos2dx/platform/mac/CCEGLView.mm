/****************************************************************************
 Copyright (c) 2010 cocos2d-x.org
 
 http://www.cocos2d-x.org
 
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 
 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.
 
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 ****************************************************************************/
#include "CCEGLView.h"
#include "EAGLView.h"
#include "CCDirectorCaller.h"
#include "CCSet.h"
#include "CCTouch.h"
#include "CCTouchDispatcher.h"

NS_CC_BEGIN

CCEGLView* CCEGLView::s_sharedView = NULL;

CCEGLView* CCEGLView::sharedOpenGLView(void)
{
    if (!s_sharedView)
    {
        s_sharedView = new CCEGLView();
    }
    return s_sharedView;
}

CCEGLView::CCEGLView(void)
{
}

CCEGLView::~CCEGLView(void)
{
    CCLOG("cocos2d: deallocing CCEGLView %p", this);
    s_sharedView = NULL;
}

bool CCEGLView::isOpenGLReady(void)
{
    return [EAGLView sharedEGLView] != NULL;
}

bool CCEGLView::setContentScaleFactor(float contentScaleFactor)
{
    return false;
}

void CCEGLView::end(void)
{
    [[CCDirectorCaller sharedDirectorCaller] end];
    
    // destroy EAGLView
    [[EAGLView sharedEGLView] removeFromSuperview];
    
    delete this;

    // 主菜单里的「退出」会走到这里：程序也要一起退出，否则只剩一个空窗口
    [NSApp performSelector:@selector(terminate:) withObject:nil afterDelay:0];
}

void CCEGLView::swapBuffers()
{
	[[EAGLView sharedEGLView] swapBuffers];
}

void CCEGLView::setIMEKeyboardState(bool bOpen)
{
    if (bOpen)
    {
        [[EAGLView sharedEGLView] becomeFirstResponder];
    }
    else
    {
        [[EAGLView sharedEGLView] resignFirstResponder];
    }
}

// 游戏固定按 1280×720 布局，再整体放大到窗口大小并居中，多出来的地方留黑边。
// 视网膜屏上按真实像素绘制。
static float pixelZoom(const CCSize &frame, float &offsetX, float &offsetY)
{
    EAGLView *view = [EAGLView sharedEGLView];
    NSSize pixels = view ? [view convertRectToBacking:[view bounds]].size : NSMakeSize(frame.width, frame.height);
    float zoom = MIN(pixels.width / frame.width, pixels.height / frame.height);
    offsetX = (pixels.width - frame.width * zoom) / 2;
    offsetY = (pixels.height - frame.height * zoom) / 2;
    return zoom;
}

void CCEGLView::setViewPortInPoints(float x , float y , float w , float h)
{
    float offsetX, offsetY;
    float zoom = pixelZoom(m_obScreenSize, offsetX, offsetY);
    glViewport((GLint)lroundf(offsetX + (x * m_fScaleX + m_obViewPortRect.origin.x) * zoom),
               (GLint)lroundf(offsetY + (y * m_fScaleY + m_obViewPortRect.origin.y) * zoom),
               (GLsizei)lroundf(w * m_fScaleX * zoom),
               (GLsizei)lroundf(h * m_fScaleY * zoom));
}

void CCEGLView::setScissorInPoints(float x , float y , float w , float h)
{
    float offsetX, offsetY;
    float zoom = pixelZoom(m_obScreenSize, offsetX, offsetY);
    glScissor((GLint)lroundf(offsetX + (x * m_fScaleX + m_obViewPortRect.origin.x) * zoom),
              (GLint)lroundf(offsetY + (y * m_fScaleY + m_obViewPortRect.origin.y) * zoom),
              (GLsizei)lroundf(w * m_fScaleX * zoom),
              (GLsizei)lroundf(h * m_fScaleY * zoom));
}

void CCEGLView::setMultiTouchMask(bool mask)
{
	//EAGLView *glView = [EAGLView sharedEGLView];
	//glView.multipleTouchEnabled = mask ? YES : NO;
}

NS_CC_END // end of namespace cocos2d;

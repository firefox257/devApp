// ./include/canvasui/canvasui_application.hpp
#ifndef CANVASUI_APPLICATION_HPP
#define CANVASUI_APPLICATION_HPP
#include "canvasui_components.hpp"
namespace cui {
inline void markContainerAll(Container*c){ if(!c)return; c->subtreeDirty=true; for(auto&ch:c->children) if(ch->isType(T_CONTAINER)) markContainerAll((Container*)ch.get()); }
// ---------------------------------------------------------------------------
// Application
// Ownership: windows vector holds shared_ptr; every back-reference is weak.
// No cuiLiveSet, no pendingDelete    closing a window just drops our ref, and
// any in-flight dispatch chain keeps it alive until propagation finishes.
// ---------------------------------------------------------------------------
inline void Application::init(int w,int h,float d){ shutdown(); W=std::max(320,w); H=std::max(240,h); dpr=clampf(d,0.5f,3.f); theme.rebuild();
pw=std::max(1,(int)std::ceil(W*dpr)); ph=std::max(1,(int)std::ceil(H*dpr)); measureCtx=std::make_unique<Canvas2D>(4,4);
wallDirty=true; taskbarDirty=true; textRectsDirty=true; renderDirty=true; inited=true; }
inline void Application::resize(int w,int h,float d){ if(!inited){init(w,h,d);return;} W=std::max(320,w); H=std::max(240,h); dpr=clampf(d,0.5f,3.f);
int nw=std::max(1,(int)std::ceil(W*dpr)),nh=std::max(1,(int)std::ceil(H*dpr));
if(nw!=pw||nh!=ph){front.reset();pw=nw;ph=nh;}
for(auto&win:windows){ if(win->maximized)win->arrange(0,0,(float)W,deskH()); else win->arrange(clampX(win->x,win->w),clampY(win->y,win->h),win->w,win->h);
win->dirty=true; win->layoutDirty=true; win->fullRedraw=true; markContainerAll(win->topbar.get()); markContainerAll(win->frame.get()); }
wallDirty=true; invalidateChrome(); }
inline void Application::shutdown(){
windows.clear();                       // refcounts drop; whole tree frees itself
front.reset(); wall.reset(); taskbar.reset(); tbW=tbH=0; measureCtx.reset(); font.reset();
textCache.clear();
focused.reset(); hovered.reset(); capture.reset(); downComp.reset();
activeWin.reset(); dragWin.reset(); dragMode=0; demoImage.reset();
logs.clear(); log.clear(); taskHits.clear(); queue.clear(); inited=false; }
inline void Application::loadFont(const unsigned char*data,size_t len){
auto f=std::make_unique<Font>();
if(f->load(data,len,32.f)){ font=std::move(f); measureCtx->font(font.get()); textCache.clear(); markAllDirty();
#ifdef DEBUG
msginfo<<"[CanvasUI] TTF loaded ("<<(uint32_t)len<<" bytes)";
#endif
} else {
#ifdef DEBUG
msgwarn<<"[CanvasUI] font load failed";
#endif
} }
inline float Application::measure(const std::string&t,float size,bool bold){ return textWidth(this,t,size,bold); }
inline void Application::sound(const char*name){ ag_ext_fire(ag_ext::main,"canvasui_sound",name); }
inline void Application::setCursor(const char*c){ if(lastCursor!=c){lastCursor=c;ag_ext_fire(ag_ext::main,"canvasui_cursor",c);} }
inline void Application::markAllDirty(){ for(auto&w:windows){ w->dirty=true; w->layoutDirty=true; w->fullRedraw=true; w->forceLayout=true; markContainerAll(w->topbar.get()); markContainerAll(w->frame.get()); } invalidateChrome(); }
inline void Application::themeChanged(){ theme.rebuild(); wallDirty=true; regenerateDemoImage(); markAllDirty();
dispatch(EV_THEME_CHANGED,activeWin.lock(),[](Event&){}); }
inline WindowPtr Application::createWindow(const std::string&title,float x,float y,float w,float h){
auto win=std::make_shared<Window>(title);
win->app=this;
win->topbar->parent=win;               // weak back-refs attached post-construction
win->frame->parent=win;                // (weak_from_this() is empty inside the ctor)
bindApp(win.get(),this);
win->frame->padL=win->frame->padR=win->frame->padT=win->frame->padB=theme.spacing; win->frame->gap=theme.spacing;
windows.push_back(win);
w=std::min(std::max(240.f,w),(float)W); h=std::min(std::max(160.f,h),deskH()); x=clampX(x,w); y=clampY(y,h);
win->arrange(x,y,w,h); win->normalRect={x,y,w,h}; win->layoutDirty=true; win->fullRedraw=true; raise(win); invalidateChrome(); return win; }
inline void Application::raise(WindowPtr win){ if(!win||win->closing)return;
// BY VALUE: `win` owns a ref, so erasing the vector element it may alias is safe.
auto it=std::find(windows.begin(),windows.end(),win); if(it==windows.end())return;
windows.erase(it); windows.push_back(win);
auto act=activeWin.lock();
if(act&&act->closing){act=nullptr;activeWin.reset();}
if(act!=win){
if(act){act->active=false;act->dirty=true;act->fullRedraw=true;dispatch(EV_WINDOW_DEACTIVATED,act,[](Event&){});}
activeWin=win; win->active=true; win->dirty=true; win->fullRedraw=true;
dispatch(EV_WINDOW_ACTIVATED,win,[](Event&){});
ag_ext_fire(ag_ext::main,"canvasui_title",win->title.c_str());
}
invalidateChrome(); }
inline void Application::closeWindow(const WindowPtr&win){ if(!win||win->closing)return; win->closing=true;
auto belongs=[&](const ComponentWeak&r){ auto c=r.lock(); return c&&c->window()==win; };
if(belongs(focused))focused.reset(); if(belongs(hovered))hovered.reset();
if(belongs(capture))capture.reset(); if(belongs(downComp))downComp.reset();
if(dragWin.lock()==win){dragWin.reset();dragMode=0;}
if(auto di=demoImage.lock(); di&&di->window()==win)demoImage.reset();
dispatch(EV_WINDOW_CLOSE,win,[](Event&){});
// No pendingDelete: erasing drops our ref. If a dispatch chain still holds the
// window, destruction happens safely when that chain releases it.
windows.erase(std::remove(windows.begin(),windows.end(),win),windows.end());
for(auto it=taskHits.begin();it!=taskHits.end();){ if(it->win.lock()==win)it=taskHits.erase(it); else ++it; }
if(activeWin.lock()==win){ activeWin.reset();
for(auto it=windows.rbegin();it!=windows.rend();++it)if(!(*it)->minimized){ WindowPtr next=*it; raise(next); break; } }
sound("close"); invalidateChrome(); }
inline void Application::windowAction(const WindowPtr&win,int action){ if(!win||win->closing)return;
if(action==0&&win->minimizable){ win->minimized=true; sound("pop"); dispatch(EV_WINDOW_MINIMIZED,win,[](Event&){});
if(activeWin.lock()==win){activeWin.reset();win->active=false;
for(auto it=windows.rbegin();it!=windows.rend();++it)if(!(*it)->minimized){ WindowPtr next=*it; raise(next); break; }} invalidateChrome(); }
else if(action==1&&win->maximizable){ if(!win->maximized){win->normalRect={win->x,win->y,win->w,win->h};win->maximized=true;win->arrange(0,0,(float)W,deskH());dispatch(EV_WINDOW_MAXIMIZED,win,[](Event&){});}
else{win->maximized=false;Rect r=win->normalRect;win->arrange(clampX(r.x,r.w),clampY(r.y,r.h),r.w,r.h);dispatch(EV_WINDOW_RESTORED,win,[](Event&){});}
win->layoutDirty=true; win->fullRedraw=true; sound("pop"); invalidateChrome(); }
else if(action==2&&win->closable)closeWindow(win); }
inline void Application::regenerateDemoImage(){ auto img=demoImage.lock(); if(!img||!img->pixels){demoImage.reset();return;} int n=img->pw;
for(int y=0;y<n;++y)for(int x=0;x<n;++x){ bool chk=((x/8)+(y/8))%2==0; uint32_t a=hsl(theme.hue+(float)x/n*90,85,theme.dark?55:50),b=theme.dark?hsl(theme.hue,20,16):hsl(theme.hue,25,88); img->pixels[y*n+x]=chk?a:b; }
img->markDirty(); }
inline void Application::publishTextRects(){ std::string json="["; bool first=true;
// Raw pointers here are BORROWED: the windows vector holds refs for this whole call.
std::function<void(Component*,float,float)> walk=[&](Component*c,float ox,float oy){
if(!c||!c->visible)return; float x=ox+c->x,y=oy+c->y;
if(c->isType(T_TEXTINPUT)||c->isType(T_TEXTAREA)){ if(!first)json+=","; first=false; char b[96]; snprintf(b,sizeof(b),"[%g,%g,%g,%g]",x,y,c->w,c->h); json+=b; }
if(c->isType(T_CONTAINER)){ float cy=y; if(c->isType(T_SCROLLVIEW))cy=y-((ScrollView*)c)->scrollY; for(auto&ch:((Container*)c)->children)walk(ch.get(),x,cy); } };
// FIX: Only publish text rects from the ACTIVE window so that touching a
// component on the top window can never trigger the keyboard proxy for a
// text field sitting behind it in another window.
auto act=activeWin.lock();
if(act&&!act->minimized&&!act->closing) walk(act->frame.get(),act->x,act->y);
json+="]"; ag_ext_fire(ag_ext::main,"canvasui_text_rects",json.c_str()); }
inline void Application::rebuildWallpaper(){
if(!wall||wall->get_width()!=pw||wall->get_height()!=ph)wall=std::make_unique<Canvas2D>(pw,ph);
Canvas2D&c=*wall; c.setTransform(dpr,0,0,dpr,0,0); c.clear(0);
auto g=std::make_unique<LinearGradient>(0,0,(float)W*.7f,(float)H); g->add_stop(0,theme.deskA); g->add_stop(1,theme.deskB);
Shape2D full; rectShape(full,0,0,(float)W,(float)H); c.fill_style(g.get()); c.stroke_style(rgba(0,0,0,0)); c.path(full);
auto rg=std::make_unique<RadialGradient>(W*.82f,H*.12f,std::max((float)W,(float)H)*.55f,W*.82f,H*.12f,0); rg->add_stop(0,theme.glow); rg->add_stop(1,withA(theme.glow,0)); c.fill_style(rg.get()); c.path(full);
if(theme.grid){ Shape2D dots; for(float gy=20;gy<H;gy+=28)for(float gx=20;gx<W;gx+=28)dots.mt(gx,gy-0.8f).lt(gx+0.8f,gy).lt(gx,gy+0.8f).lt(gx-0.8f,gy).close();
paintShape(c,dots,withA(theme.text,theme.dark?22:30),0); }
Shape2D ring; ring.mt(W*.86f+130,H*.2f).at(W*.86f,H*.2f,130,0,6.2832f,false).close(); paintShape(c,ring,0,withA(theme.accent,30),1.5f);
wallDirty=false; ++wallVer; }
inline void Application::renderTaskbar(){
int nw=pw,nh=std::max(1,(int)std::ceil(taskbarH*dpr));
if(!taskbar||tbW!=nw||tbH!=nh){ taskbar=std::make_unique<Canvas2D>(nw,nh); tbW=nw; tbH=nh; }
taskbar->setTransform(dpr,0,0,dpr,0,0); taskbar->clear(0);
taskbar->save(); taskbar->translate(0,-(float)(H-taskbarH)); drawTaskbar(*taskbar); taskbar->restore();
++taskbarVer; taskbarDirty=false; }
inline void Application::publishScene(){
sceneJson.clear(); sceneJson.reserve(1024);
char b[256];
// tw/th = PHYSICAL texture size; x/y/w/h = LOGICAL quad rect. Never conflate.
snprintf(b,sizeof(b),
"{\"seq\":%u,\"lw\":%d,\"lh\":%d,\"bg\":{\"ptr\":%u,\"tw\":%d,\"th\":%d,\"ver\":%u},"
"\"tb\":{\"ptr\":%u,\"tw\":%d,\"th\":%d,\"x\":0,\"y\":%d,\"w\":%d,\"h\":%d,\"ver\":%u},\"wins\":[",
seq,W,H,(uint32_t)(uintptr_t)wall->get_buffer(),pw,ph,wallVer,
taskbar?(uint32_t)(uintptr_t)taskbar->get_buffer():0u,tbW,tbH,H-taskbarH,W,taskbarH,taskbarVer);
sceneJson+=b;
bool first=true; int z=0;
for(auto&win:windows){
if(win->minimized||!win->buf)continue;
float t=easeOut(win->animT),bw=win->w+2*Window::M,bh=win->h+2*Window::M,sc=0.94f+0.06f*t;
float dw=bw*sc,dh=bh*sc,dx=win->x-Window::M+(bw-dw)*.5f,dy=win->y-Window::M+(bh-dh)*.5f;
float a=clampf(theme.winOpacity,0.3f,1.f)*(0.4f+0.6f*t);
snprintf(b,sizeof(b),
"%s{\"ptr\":%u,\"tw\":%d,\"th\":%d,\"x\":%g,\"y\":%g,\"w\":%g,\"h\":%g,\"z\":%d,\"ver\":%u,\"a\":%g}",
first?"":",",(uint32_t)(uintptr_t)win->buf->get_buffer(),win->bufW,win->bufH,dx,dy,dw,dh,z++,win->texVer,a);
sceneJson+=b; first=false;
}
sceneJson+="]}";
ag_ext_fire(ag_ext::main,"canvasui_present",sceneJson.c_str());
}
inline void Application::repaint(){
if(!inited)return;
wallDirty=true; taskbarDirty=true; textRectsDirty=true;
for(auto&win:windows){ win->dirty=true; win->fullRedraw=true; }
render();
}
inline void Application::composeSnapshot(){
if(!inited)return;
if(!front||front->get_width()!=pw||front->get_height()!=ph)front=std::make_unique<Canvas2D>(pw,ph);
if(wallDirty||!wall)rebuildWallpaper();
for(auto&win:windows)if(win->dirty&&!win->minimized)win->render();
if(taskbarDirty||!taskbar)renderTaskbar();
Canvas2D&c=*front; c.setTransform(dpr,0,0,dpr,0,0); c.clear(0);
c.image_smoothing_enabled(false);
c.draw_pixels(wall->get_buffer(),pw,ph,0,0,(float)W,(float)H);
for(auto&win:windows){ if(win->minimized||!win->buf)continue;
float t=easeOut(win->animT),bw=win->w+2*Window::M,bh=win->h+2*Window::M,sc=0.94f+0.06f*t;
float dw=bw*sc,dh=bh*sc,dx=win->x-Window::M+(bw-dw)*.5f,dy=win->y-Window::M+(bh-dh)*.5f;
c.global_alpha(clampf(theme.winOpacity,0.3f,1.f)*(0.4f+0.6f*t));
c.draw_pixels(win->buf->get_buffer(),win->bufW,win->bufH,dx,dy,dw,dh);
c.global_alpha(1.f); }
if(taskbar)c.draw_pixels(taskbar->get_buffer(),tbW,tbH,0,(float)(H-taskbarH),(float)W,(float)taskbarH);
c.image_smoothing_enabled(true);
}
inline void Application::logEvent(uint32_t type,Component*target){ if(type==EV_POINTER_MOVE||type==EV_POINTER_ENTER||type==EV_POINTER_LEAVE)return;
const char*n="Event"; uint32_t cat=3;
switch(type){ case EV_POINTER_DOWN:n="PointerDown";cat=0;break; case EV_POINTER_UP:n="PointerUp";cat=0;break; case EV_CLICK:n="Click";cat=0;break;
case EV_DBLCLICK:n="DoubleClick";cat=0;break; case EV_CONTEXTMENU:n="ContextMenu";cat=0;break; case EV_WHEEL:n="Wheel";cat=0;break;
case EV_KEY_DOWN:n="KeyDown";cat=1;break; case EV_CHAR:n="Char";cat=1;break; case EV_PASTE:n="Paste";cat=1;break;
case EV_FOCUS:n="Focus";cat=2;break; case EV_BLUR:n="Blur";cat=2;break; case EV_INPUT:n="Input";cat=2;break; case EV_CHANGE:n="Change";cat=2;break;
case EV_TOGGLE:n="Toggle";cat=2;break; case EV_SCROLL:n="Scroll";cat=0;break; case EV_WINDOW_CLOSE:n="WindowClose";break;
case EV_WINDOW_RESIZED:n="WindowResized";break; case EV_WINDOW_MOVED:n="WindowMoved";break; case EV_WINDOW_MINIMIZED:n="WindowMinimized";break;
case EV_WINDOW_MAXIMIZED:n="WindowMaximized";break; case EV_WINDOW_RESTORED:n="WindowRestored";break; case EV_WINDOW_ACTIVATED:n="WindowActivated";break;
case EV_WINDOW_DEACTIVATED:n="WindowDeactivated";break; case EV_THEME_CHANGED:n="ThemeChanged";break; }
std::string tn=target?(target->name.empty()?std::string("comp#")+std::to_string(target->type()):target->name):"app";
if(target&&target->isType(T_WINDOW))tn="win:"+((Window*)target)->title;
log.push_back({n,tn,nowMs,cat}); if(log.size()>64)log.erase(log.begin());
// Expired weak refs are pruned here    LogPanel needs no unregister destructor.
for(auto it=logs.begin();it!=logs.end();){ if(auto lp=it->lock()){lp->markDirty();++it;} else it=logs.erase(it); } }
inline void Application::dispatch(uint32_t type,const ComponentPtr&target,const std::function<void(Event&)>&fill){
if(!target)return; logEvent(type,target.get());
// The chain OWNS refs for the whole propagation: handlers may detach or close
// their window mid-event; objects stay alive until dispatch returns.
std::vector<ComponentPtr>chain; for(ComponentPtr c=target;c;c=c->parentPtr())chain.push_back(c);
Event e; e.type=type; e.target=target.get(); fill(e);
for(auto it=chain.rbegin();it!=chain.rend()&&!e._stop;++it){ e.current=it->get();
for(auto&l:(*it)->listeners)if(l.type==type&&l.capture){l.fn(e);if(e._stop)break;} }
for(auto&c:chain){ if(e._stop)break; e.current=c.get(); float ax,ay; c->absolute(ax,ay); e.localX=e.screenX-ax; e.localY=e.screenY-ay;
c->onEvent(e); for(auto&l:c->listeners)if(l.type==type&&!l.capture){l.fn(e);if(e._stop)break;} } }
inline void Application::setFocused(const ComponentPtr&c){
auto old=focused.lock();
if(old==c)return;
if(old){old->focused=false;old->markDirty();dispatch(EV_BLUR,old,[](Event&){});}
focused=c;
if(c){c->focused=true;c->markDirty();auto win=c->window();if(win&&win!=activeWin.lock())raise(win);dispatch(EV_FOCUS,c,[](Event&){});}
caretPhase=0; }
inline void Application::collectFocusables(const ComponentPtr&c,std::vector<ComponentPtr>&out){ if(!c||!c->visible||!c->enabled)return; if(c->focusable)out.push_back(c);
if(c->isType(T_CONTAINER))for(auto&ch:((Container*)c.get())->children)collectFocusables(ch,out); }
inline void Application::cycleFocus(bool reverse){ auto act=activeWin.lock(); if(!act)return;
std::vector<ComponentPtr>f; collectFocusables(act->topbar,f); collectFocusables(act->frame,f); if(f.empty())return;
auto fl=focused.lock(); int idx=-1; for(size_t i=0;i<f.size();++i)if(f[i]==fl){idx=(int)i;break;} int n=(int)f.size();
int next=reverse?(idx<=0?n-1:idx-1):(idx+1>=n?0:idx+1); setFocused(f[next]); }
inline ComponentPtr Application::hitWindow(float sx,float sy,WindowPtr&win,std::vector<ComponentPtr>&chain){
for(auto it=windows.rbegin();it!=windows.rend();++it){ const WindowPtr&wn=*it;
if(wn->minimized||wn->closing)continue; if(sx<wn->x||sx>=wn->x+wn->w||sy<wn->y||sy>=wn->y+wn->h)continue;
float lx=sx-wn->x,ly=sy-wn->y;
win=wn;
chain.clear(); ComponentPtr hit;
if(ly<theme.titleH)hit=wn->topbar->hitChild(lx-wn->topbar->x,ly-wn->topbar->y,chain);
else hit=wn->frame->hitChild(lx-wn->frame->x,ly-wn->frame->y,chain);
if(hit){
std::vector<ComponentPtr>full;
for(ComponentPtr c=hit;c;c=c->parentPtr())full.push_back(c);
chain.assign(full.rbegin(),full.rend());
return hit;
}
// If no child was hit, but we are inside the window body, return the Window itself.
// This ensures the event is captured by this window and does not propagate to windows behind.
chain.push_back(wn);
return wn;
}
win=nullptr; chain.clear(); return nullptr; }
inline int Application::gripMask(Window*win,float sx,float sy)const{ if(!win->resizable||win->maximized)return 0; const float B=7; int m=0;
bool inside=sx>=win->x-3&&sx<=win->x+win->w+3&&sy>=win->y-3&&sy<=win->y+win->h+3; if(!inside)return 0;
if(sx<win->x+B)m|=1; if(sx>win->x+win->w-B)m|=2; if(sy<win->y+B)m|=4; if(sy>win->y+win->h-B)m|=8; return m; }
inline const char*Application::gripCursor(int m)const{ switch(m){ case 1:case 2:return "ew-resize"; case 4:case 8:return "ns-resize"; case 5:case 10:return "nwse-resize"; case 6:case 9:return "nesw-resize"; default:return "default"; } }
inline void Application::pointerDown(const InputEvent&ev){ float sx=ev.x,sy=ev.y; downX=sx;downY=sy;downTime=nowMs;downComp.reset();
if(sy>=H-taskbarH){ for(auto&th:taskHits){ if(!th.r.contains(sx,sy))continue;
if(th.plus){spawnScratch();return;}
auto tw=th.win.lock();
if(tw&&!tw->closing){ if(tw->minimized){tw->minimized=false;tw->dirty=true;tw->layoutDirty=true;raise(tw);sound("open");}
else if(activeWin.lock()==tw)windowAction(tw,0); else raise(tw); }
renderDirty=true; return; } return; }
WindowPtr win; std::vector<ComponentPtr>chain; ComponentPtr hit=hitWindow(sx,sy,win,chain);
if(!win){setFocused(nullptr);return;} raise(win);
if(ev.button==2){ if(hit)dispatch(EV_CONTEXTMENU,hit,[&](Event&e){e.screenX=sx;e.screenY=sy;e.button=2;e.pointerType=ev.pointerType;}); return; }
int gm=gripMask(win.get(),sx,sy); if(gm){ dragWin=win;dragMode=2;resizeEdges=gm;dragStartRect={win->x,win->y,win->w,win->h};dragStartX=sx;dragStartY=sy;setCursor(gripCursor(gm));return; }
// FIX: hitWindow now returns the Window itself (not nullptr) when no interactive
// child is hit. Treat "hit is the window" as "empty space" for title-bar drag.
bool emptySpace=!hit||hit.get()==win.get();
if(emptySpace&&sy-win->y<theme.titleH&&win->movable&&!win->maximized){ dragWin=win;dragMode=1;dragStartRect={win->x,win->y,win->w,win->h};dragStartX=sx;dragStartY=sy;setCursor("grabbing");return; }
if(hit){
capture=hit;downComp=hit;hit->pressed=true;hit->markDirty();
if(hit->focusable)setFocused(hit);
for(auto p=hit->parentPtr();p;p=p->parentPtr()){
if(p->isType(T_SCROLLVIEW)){
auto sv=std::static_pointer_cast<ScrollView>(p);
sv->pressArmed=true; sv->scrollActive=false;
float ax,ay; sv->absolute(ax,ay);
sv->pressY=sy-ay; sv->pressScroll=sv->scrollY;
}
}
dispatch(EV_POINTER_DOWN,hit,[&](Event&e){e.screenX=sx;e.screenY=sy;e.button=ev.button;e.modifiers=ev.modifiers;e.pointerType=ev.pointerType;});
}
else setFocused(nullptr); }
inline void Application::pointerMove(const InputEvent&ev){ float sx=ev.x,sy=ev.y;
if(dragMode){ auto dw=dragWin.lock(); if(!dw||dw->closing){dragMode=0;dragWin.reset();return;}
float dx=sx-dragStartX,dy=sy-dragStartY; Rect r=dragStartRect;
if(dragMode==1)dw->arrange(clampX(r.x+dx,r.w),clampY(r.y+dy,r.h),r.w,r.h);
else{ float nx=r.x,ny=r.y,nw2=r.w,nh2=r.h;
if(resizeEdges&1){nx=r.x+dx;nw2=r.w-dx;} if(resizeEdges&2)nw2=r.w+dx; if(resizeEdges&4){ny=r.y+dy;nh2=r.h-dy;} if(resizeEdges&8)nh2=r.h+dy;
if(nw2<240){if(resizeEdges&1)nx=r.x+r.w-240;nw2=240;} if(nh2<160){if(resizeEdges&4)ny=r.y+r.h-160;nh2=160;}
nw2=std::min(nw2,(float)W); nh2=std::min(nh2,deskH()); dw->arrange(clampX(nx,nw2),clampY(ny,nh2),nw2,nh2); dispatch(EV_WINDOW_RESIZED,dw,[](Event&){}); }
renderDirty=true; return; }
if(auto cap=capture.lock()){
for(auto p=cap->parentPtr();p;p=p->parentPtr()){
if(!p->isType(T_SCROLLVIEW))continue;
auto sv=std::static_pointer_cast<ScrollView>(p);
if(!sv->pressArmed)continue;
float ax,ay; sv->absolute(ax,ay);
float dy=(sy-ay)-sv->pressY;
if(!sv->scrollActive){
if(std::fabs(dy)>=6.f&&sv->maxScroll()>0.5f){
sv->scrollActive=true;
if(cap!=sv){cap->pressed=false;cap->markDirty();}
capture=sv; downComp.reset();
break;
}
} else break;
}
if(auto target=capture.lock())dispatch(EV_POINTER_MOVE,target,[&](Event&e){e.screenX=sx;e.screenY=sy;e.dx=ev.dx;e.dy=ev.dy;e.modifiers=ev.modifiers;e.pointerType=ev.pointerType;});
return;
}
capture.reset(); downComp.reset();
updateHover(sx,sy); }
inline void Application::updateHover(float sx,float sy){
auto old=hovered.lock();
WindowPtr win; std::vector<ComponentPtr>chain; ComponentPtr hit=hitWindow(sx,sy,win,chain);
if(old!=hit){ if(old){old->hovered=false;old->markDirty();dispatch(EV_POINTER_LEAVE,old,[&](Event&e){e.screenX=sx;e.screenY=sy;});}
hovered=hit; if(hit){hit->hovered=true;hit->markDirty();dispatch(EV_POINTER_ENTER,hit,[&](Event&e){e.screenX=sx;e.screenY=sy;});} }
const char*cur="default";
if(sy>=H-taskbarH){ for(auto&th:taskHits)if(th.r.contains(sx,sy))cur="pointer"; }
else if(win){ int gm=gripMask(win.get(),sx,sy); if(gm)cur=gripCursor(gm); else if(hit&&hit.get()!=win.get())cur=hit->cursor(); else if(sy-win->y<theme.titleH&&win->movable&&!win->maximized)cur="grab"; }
setCursor(cur); }
inline void Application::pointerUp(const InputEvent&ev){ float sx=ev.x,sy=ev.y;
if(dragMode){ auto dw=dragWin.lock(); if(dw&&dragMode==1)dispatch(EV_WINDOW_MOVED,dw,[](Event&){}); dragMode=0;dragWin.reset();updateHover(sx,sy);return; }
if(auto c=capture.lock()){
c->pressed=false;c->markDirty(); dispatch(EV_POINTER_UP,c,[&](Event&e){e.screenX=sx;e.screenY=sy;e.modifiers=ev.modifiers;e.pointerType=ev.pointerType;});
if(capture.lock()==c){ float ax,ay; c->absolute(ax,ay);
auto dc=downComp.lock();
bool same=dc&&dc==c&&c->hitTest(sx-ax,sy-ay);
float dist=std::fabs(sx-downX)+std::fabs(sy-downY);
if(same&&dist<8&&nowMs-downTime<600&&ev.button==0){ bool dbl=(nowMs-lastClickTime<350&&std::fabs(sx-lastClickX)+std::fabs(sy-lastClickY)<8);
dispatch(EV_CLICK,c,[&](Event&e){e.screenX=sx;e.screenY=sy;e.clickCount=dbl?2:1;e.pointerType=ev.pointerType;});
if(dbl&&capture.lock()==c)dispatch(EV_DBLCLICK,c,[&](Event&e){e.screenX=sx;e.screenY=sy;e.pointerType=ev.pointerType;});
lastClickTime=nowMs;lastClickX=sx;lastClickY=sy; } }
}
capture.reset(); downComp.reset();
updateHover(sx,sy); }
inline void Application::wheel(const InputEvent&ev){
ComponentPtr hit=hovered.lock();
if(!hit){ WindowPtr win; std::vector<ComponentPtr>chain; hit=hitWindow(ev.x,ev.y,win,chain); }
if(hit)dispatch(EV_WHEEL,hit,[&](Event&e){e.screenX=ev.x;e.screenY=ev.y;e.dy=ev.dy;e.dx=ev.dx;e.modifiers=ev.modifiers;}); }
inline void Application::keyDown(const InputEvent&ev){ if(ev.keyCode==K_TAB){cycleFocus((ev.modifiers&MOD_SHIFT)!=0);return;}
if(auto f=focused.lock())dispatch(EV_KEY_DOWN,f,[&](Event&e){e.keyCode=ev.keyCode;e.modifiers=ev.modifiers;}); }
inline void Application::keyUp(const InputEvent&ev){ if(auto f=focused.lock())dispatch(EV_KEY_UP,f,[&](Event&e){e.keyCode=ev.keyCode;e.modifiers=ev.modifiers;}); }
inline void Application::charInput(const InputEvent&ev){ if(auto f=focused.lock())dispatch(EV_CHAR,f,[&](Event&e){e.codePoint=ev.codePoint;e.modifiers=ev.modifiers;}); }
inline void Application::pasteText(const std::string&t){ clipboard=t; if(auto f=focused.lock())dispatch(EV_PASTE,f,[](Event&){}); }
inline void Application::handleRaw(const InputEvent&ev){ switch(ev.type){ case RAW_DOWN:pointerDown(ev);break; case RAW_MOVE:pointerMove(ev);break; case RAW_UP:pointerUp(ev);break;
case RAW_WHEEL:wheel(ev);break; case RAW_KEYDOWN:keyDown(ev);break; case RAW_KEYUP:keyUp(ev);break; case RAW_CHAR:charInput(ev);break;
case RAW_CANCEL: if(auto c=capture.lock()){c->pressed=false;c->markDirty();} capture.reset(); downComp.reset(); dragMode=0;dragWin.reset();break;
case RAW_LEAVE: if(!capture.lock()&&!dragMode)updateHover(-1000,-1000);break; } }
inline void Application::updateTree(const ComponentPtr&c,float dt){ if(!c)return; c->update(dt); if(c->isType(T_CONTAINER))for(auto&ch:((Container*)c.get())->children)updateTree(ch,dt); }
inline void Application::drawTree(Canvas2D&ctx,const ComponentPtr&c){ if(!c||!c->visible||c->opacity<=0.001f)return; ctx.save(); ctx.translate(c->x,c->y); if(c->opacity<1.f)ctx.global_alpha(c->opacity); c->draw(ctx); ctx.restore(); }
inline void Application::drawTaskbar(Canvas2D&ctx){ taskHits.clear(); bool compact=W<700; float y=(float)(H-taskbarH);
Shape2D bg; rectShape(bg,0,y,(float)W,(float)H-y); paintShape(ctx,bg,theme.taskbar,0);
Shape2D ln; ln.mt(0,y+0.5f).lt((float)W,y+0.5f); paintShape(ctx,ln,0,theme.border,1.f);
float bh=24,by=y+(taskbarH-bh)*.5f,size=theme.fs(compact?0.8f:0.9f),px=W-34,x=8,maxBw=compact?76.f:170.f,minBw=compact?40.f:80.f,limit=px-8;
for(auto&win:windows){ float bw=clampf(textWidth(this,win->title,size,true)+(compact?14:26),minBw,maxBw); if(x+bw>limit)break;
bool act=win==activeWin.lock()&&!win->minimized; Shape2D s; roundRect(s,x,by,bw,bh,6);
paintShape(ctx,s,act?theme.accentSoft:withA(theme.field,140),act?withA(theme.accent,150):theme.border,1.f);
uint32_t tc=win->minimized?theme.textDim:(act?theme.text:theme.taskText);
drawText(ctx,this,elideText(this,win->title,size,true,bw-12),x+6,by+bh*.5f+size*.36f,size,tc,0,true);
if(act){Shape2D u;roundRect(u,x+6,by+bh-3,bw-12,2,1);paintShape(ctx,u,theme.accent,0);}
taskHits.push_back({{x,by,bw,bh},win,false}); x+=bw+5; }
Shape2D pb; roundRect(pb,px,by,24,bh,6); paintShape(ctx,pb,withA(theme.accent,40),withA(theme.accent,130),1.f);
Shape2D plus; plus.mt(px+12,by+7).lt(px+12,by+17); plus.mt(px+7,by+12).lt(px+17,by+12); plus.set_line_cap(Shape2D::CAP_ROUND); paintShape(ctx,plus,0,theme.accent,1.8f);
taskHits.push_back({{px,by,24,bh},WindowWeak{},true});
if(!compact){ char stats[96]; snprintf(stats,sizeof(stats),"ui 1  |  %d fps  |  %dx%d",fps,W,H); drawText(ctx,this,stats,px-12,by+bh*.5f+size*.34f,size*.9f,theme.taskText,2); } }
inline void Application::render(){
if(wallDirty||!wall)rebuildWallpaper();
for(auto&win:windows)if(win->dirty&&!win->minimized)win->render();
if(taskbarDirty||!taskbar)renderTaskbar();
++seq;
publishScene();
if(textRectsDirty){ publishTextRects(); textRectsDirty=false; }
renderDirty=false; ++renderCount; ++fpsCount;
}
inline uint32_t Application::tick(uint32_t timeMs){ if(!inited)return 0; nowMs=timeMs; float dt=lastTick?clampf((timeMs-lastTick)*.001f,0.f,.1f):.016f; lastTick=timeMs;
std::vector<InputEvent>q; q.swap(queue); for(auto&ev:q)handleRaw(ev);
// Shared snapshot: handlers above (or below) may close windows mid-tick;
// the snapshot keeps them alive and iteration stable. No pendingDelete.
std::vector<WindowPtr>wins=windows;
for(auto&win:wins){ if(win->closing)continue; if(win->layoutDirty&&!win->minimized){win->layoutDirty=false;win->arrange(win->x,win->y,win->w,win->h);renderDirty=true;} }
for(auto&win:wins){ if(win->closing)continue; if(win->animT<1.f){win->animT=std::min(1.f,win->animT+dt*5.f);renderDirty=true;} if(!win->minimized){updateTree(win->topbar,dt);updateTree(win->frame,dt);} }
if(auto f=focused.lock(); f&&(f->isType(T_TEXTINPUT)||f->isType(T_TEXTAREA))){ int phase=(int)((timeMs/530)%2); if(phase!=caretPhase){caretPhase=phase;f->markDirty();} }
if(timeMs-fpsStart>=1000){fps=fpsCount;fpsCount=0;fpsStart=timeMs;taskbarDirty=true;renderDirty=true;}
if(renderDirty)render();
return seq; }
inline void Application::spawnScratch(){ if(windows.size()>=8){sound("close");return;} static int scratchN=0;
float ox=40+(scratchN%5)*30,oy=40+(scratchN%5)*26; ++scratchN;
float w=std::min(320.f,(float)W-24),h=std::min(280.f,deskH()-24);
auto win=createWindow("Scratch "+std::to_string(scratchN),ox,oy,w,h);
auto pad=std::make_shared<CanvasPad>(); pad->brushColor=theme.accent; pad->brushSize=4; win->frame->add(pad);
auto hint=std::make_shared<Label>("draw here - Ctrl+Z undo"); hint->role=1; hint->sizeMult=0.85f; win->frame->add(hint); sound("open"); }
} // namespace cui
#endif // CANVASUI_APPLICATION_HPP
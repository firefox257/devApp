// ./include/canvasui/canvasui_core.hpp
#ifndef CANVASUI_CORE_HPP
#define CANVASUI_CORE_HPP
#include <autogen.hpp>
#include <graphics/canvas2d.hpp>
#include <functional>
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <algorithm>
namespace cui {
struct Rect {
float x=0,y=0,w=0,h=0;
bool contains(float px,float py) const { return px>=x&&px<x+w&&py>=y&&py<y+h; }
};
static inline float clampf(float v,float a,float b){ return v<a?a:(v>b?b:v); }
static inline float easeOut(float t){ t=clampf(t,0.f,1.f); return 1.f-(1.f-t)*(1.f-t)*(1.f-t); }
static inline uint32_t hsl(float h,float s,float l,float a=1.f){
h=std::fmod(h,360.f); if(h<0)h+=360.f; s=clampf(s*.01f,0.f,1.f); l=clampf(l*.01f,0.f,1.f);
float c=(1.f-std::fabs(2.f*l-1.f))*s, x=c*(1.f-std::fabs(std::fmod(h/60.f,2.f)-1.f)), m=l-c*.5f,r=0,g=0,b=0;
if(h<60){r=c;g=x;} else if(h<120){r=x;g=c;} else if(h<180){g=c;b=x;} else if(h<240){g=x;b=c;} else if(h<300){r=x;b=c;} else {r=c;b=x;}
return rgba((uint8_t)((r+m)*255.f+.5f),(uint8_t)((g+m)*255.f+.5f),(uint8_t)((b+m)*255.f+.5f),(uint8_t)(a*255.f+.5f));
}
static inline uint32_t mixc(uint32_t a,uint32_t b,float t){
t=clampf(t,0.f,1.f);
auto ch=[&](int s){ return (uint32_t)(((a>>s)&255)*(1-t)+((b>>s)&255)*t+.5f); };
return (ch(24)<<24)|(ch(16)<<16)|(ch(8)<<8)|ch(0);
}
static inline uint32_t withA(uint32_t c,uint8_t a){ return (c&0x00FFFFFFu)|((uint32_t)a<<24); }
static inline bool isLight(uint32_t c){ float l=(0.2126f*(c&255)+0.7152f*((c>>8)&255)+0.0722f*((c>>16)&255))/255.f; return l>0.55f; }
static inline void roundRect(Shape2D&s,float x,float y,float w,float h,float r){
r=clampf(r,0.f,std::min(w,h)*.5f);
s.mt(x+r,y).lt(x+w-r,y).qt(x+w,y,x+w,y+r).lt(x+w,y+h-r).qt(x+w,y+h,x+w-r,y+h).lt(x+r,y+h).qt(x,y+h,x,y+h-r).lt(x,y+r).qt(x,y,x+r,y).close();
}
static inline void roundRectTop(Shape2D&s,float x,float y,float w,float h,float r){
r=clampf(r,0.f,std::min(w,h)*.5f);
s.mt(x+r,y).lt(x+w-r,y).qt(x+w,y,x+w,y+r).lt(x+w,y+h).lt(x,y+h).lt(x,y+r).qt(x,y,x+r,y).close();
}
static inline void rectShape(Shape2D&s,float x,float y,float w,float h){
s.commands.clear(); s.mt(x,y).lt(x+w,y).lt(x+w,y+h).lt(x,y+h).close();
}
static inline void paintShape(Canvas2D&ctx,Shape2D&s,uint32_t fill,uint32_t stroke,float lw=0.f){
s.set_line_width(lw); ctx.fill_style(fill); ctx.stroke_style(stroke); ctx.path(s);
}
static inline bool hitTestRoundRect(float px,float py,float x,float y,float w,float h,float r){
if(px<x||px>=x+w||py<y||py>=y+h)return false;
r=clampf(r,0.f,std::min(w,h)*.5f);
if(r<0.5f)return true;
if(px<x+r&&py<y+r){ float dx=px-(x+r),dy=py-(y+r); return dx*dx+dy*dy<=r*r; }
if(px>x+w-r&&py<y+r){ float dx=px-(x+w-r),dy=py-(y+r); return dx*dx+dy*dy<=r*r; }
if(px<x+r&&py>y+h-r){ float dx=px-(x+r),dy=py-(y+h-r); return dx*dx+dy*dy<=r*r; }
if(px>x+w-r&&py>y+h-r){ float dx=px-(x+w-r),dy=py-(y+h-r); return dx*dx+dy*dy<=r*r; }
return true;
}
struct DirtyRect {
float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;
bool empty()const{ return x1<=x0||y1<=y0; }
void reset(){ x0=y0=1e9f; x1=y1=-1e9f; }
void add(float x,float y,float w,float h,float pad=0.f){
x-=pad;y-=pad;w+=pad*2.f;h+=pad*2.f;
if(x<x0)x0=x; if(y<y0)y0=y; if(x+w>x1)x1=x+w; if(y+h>y1)y1=y+h;
}
};
struct ClipRect {
std::unique_ptr<ClipPath> cp; std::unique_ptr<Shape2D> sh; float cw=-1,chh=-1,cr=-1;
void begin(Canvas2D& ctx,float w,float h,float radius=0.f){
if(w<=2||h<=2)return;
if(!cp){ cp=std::make_unique<ClipPath>(); sh=std::make_unique<Shape2D>(); cp->set_units(ClipPath::Units::UserSpaceOnUse); }
if(cw!=w||chh!=h||cr!=radius){
cw=w; chh=h; cr=radius;
if(radius>0.5f) roundRect(*sh,1,1,w-2,h-2,radius);
else rectShape(*sh,1,1,w-2,h-2);
cp->clear(); cp->add(*sh);
}
ctx.set_clip(cp.get());
}
void end(Canvas2D& ctx){ ctx.clear_clip(); }
};
static inline int cpLen(unsigned char c){ return c<0x80?1:(c<0xE0?2:(c<0xF0?3:4)); }
static inline uint32_t decodeCp(const std::string&s,size_t&i){
unsigned char c=(unsigned char)s[i]; int n=cpLen(c);
uint32_t cp=(n==1)?(uint32_t)c:(uint32_t)(c&(0x7F>>n)); ++i;
for(int k=1;k<n&&i<s.size();++k) cp=(cp<<6)|((unsigned char)s[i++]&0x3F); return cp;
}
static inline size_t prevCp(const std::string&s,size_t i){ if(i==0)return 0; --i; while(i>0&&((unsigned char)s[i]&0xC0)==0x80)--i; return i; }
static inline size_t nextCp(const std::string&s,size_t i){ if(i>=s.size())return s.size(); i+=cpLen((unsigned char)s[i]); return std::min(i,s.size()); }
static inline void encodeCp(uint32_t cp,std::string&out){
if(cp<0x80)out+=(char)cp;
else if(cp<0x800){out+=(char)(0xC0|(cp>>6));out+=(char)(0x80|(cp&63));}
else if(cp<0x10000){out+=(char)(0xE0|(cp>>12));out+=(char)(0x80|((cp>>6)&63));out+=(char)(0x80|(cp&63));}
else{out+=(char)(0xF0|(cp>>18));out+=(char)(0x80|((cp>>12)&63));out+=(char)(0x80|((cp>>6)&63));out+=(char)(0x80|(cp&63));}
}
enum RawInput:uint32_t{ RAW_DOWN=1,RAW_UP=2,RAW_MOVE=3,RAW_WHEEL=4,RAW_KEYDOWN=5,RAW_KEYUP=6,RAW_CHAR=7,RAW_CANCEL=8,RAW_LEAVE=9,RAW_PASTE=10 };
enum EventType:uint32_t{ EV_POINTER_DOWN=0x0100,EV_POINTER_UP,EV_POINTER_MOVE,EV_POINTER_ENTER,EV_POINTER_LEAVE,EV_CLICK,EV_DBLCLICK,EV_CONTEXTMENU,EV_WHEEL,
EV_KEY_DOWN=0x0300,EV_KEY_UP,EV_CHAR,EV_PASTE,EV_FOCUS=0x0400,EV_BLUR,EV_INPUT=0x0500,EV_CHANGE,EV_TOGGLE,EV_SELECT,EV_SCROLL,
EV_WINDOW_CLOSE=0x0600,EV_WINDOW_RESIZED,EV_WINDOW_MOVED,EV_WINDOW_MINIMIZED,EV_WINDOW_MAXIMIZED,EV_WINDOW_RESTORED,EV_WINDOW_ACTIVATED,EV_WINDOW_DEACTIVATED,
EV_THEME_CHANGED=0x0700,EV_USER=0x1000 };
enum KeyCode:uint32_t{ K_BACKSPACE=8,K_TAB=9,K_ENTER=13,K_SHIFT=16,K_CTRL=17,K_ALT=18,K_ESCAPE=27,K_SPACE=32,K_END=35,K_HOME=36,K_LEFT=37,K_UP=38,K_RIGHT=39,K_DOWN=40,K_DELETE=46,K_A=65,K_C=67,K_V=86,K_X=88,K_Z=90,K_META=91 };
enum ModMask:uint32_t{ MOD_SHIFT=1,MOD_CTRL=2,MOD_ALT=4,MOD_META=8 };
enum LayoutMode:uint32_t{ LAYOUT_ABSOLUTE=0,LAYOUT_STACK_V,LAYOUT_STACK_H,LAYOUT_DOCK };
enum SizeKind:uint32_t{ SIZE_FIXED=0,SIZE_AUTO,SIZE_FILL,SIZE_PERCENT };
enum Align:uint32_t{ ALIGN_START=0,ALIGN_CENTER,ALIGN_END,ALIGN_STRETCH };
enum TypeId:uint32_t{ T_COMPONENT=1,T_CONTAINER,T_WINDOW,T_TOPBAR,T_FRAME,T_LABEL,T_BUTTON,T_TEXTINPUT,T_TEXTAREA,T_CHECKBOX,T_RADIO,T_RADIOGROUP,T_SLIDER,T_TOGGLE,T_CANVASPAD,T_LOG,T_PROGRESS,T_IMAGE,T_SWATCH,T_DOT,T_SCROLLVIEW };
#define CUI_ROOT_TYPE(ID) static constexpr uint32_t kType=ID; virtual uint32_t type() const { return ID; } virtual bool isType(uint32_t t) const { return t==ID; }
#define CUI_TYPE(ID,BASE) static constexpr uint32_t kType=ID; uint32_t type() const override { return ID; } bool isType(uint32_t t) const override { return t==ID||BASE::isType(t); }
struct InputEvent{ uint32_t type,windowHint; float x,y,dx,dy; uint32_t button,buttonsMask,modifiers,keyCode,codePoint,pointerId,pointerType; float pressure; uint32_t clickCount,flags; };
static_assert(sizeof(InputEvent)==64,"InputEvent must be 64 bytes");
class Component; class Container; class Window; class Application;
class TopBar; class Frame; class ScrollView; class RadioGroup; class ImageComp; class LogPanel;
using ComponentPtr  = std::shared_ptr<Component>;
using ComponentWeak = std::weak_ptr<Component>;
using ContainerPtr  = std::shared_ptr<Container>;
using WindowPtr     = std::shared_ptr<Window>;
using WindowWeak    = std::weak_ptr<Window>;
using TopBarPtr     = std::shared_ptr<TopBar>;
using FramePtr      = std::shared_ptr<Frame>;
struct Event{ uint32_t type=0; Component*target=nullptr; Component*current=nullptr;
float localX=0,localY=0,screenX=0,screenY=0,dx=0,dy=0;
uint32_t button=0,modifiers=0,keyCode=0,codePoint=0,clickCount=0; uint32_t pointerType=0; float value=0;
bool _stop=false,_default=false; void stopPropagation(){_stop=true;} void preventDefault(){_default=true;} bool defaultPrevented()const{return _default;} };
struct SizeSpec{ uint32_t kind=SIZE_AUTO; float value=0;
static SizeSpec fixed(float v){return{SIZE_FIXED,v};} static SizeSpec auto_(){return{SIZE_AUTO,0};}
static SizeSpec fill(float w=1){return{SIZE_FILL,w};} static SizeSpec percent(float p){return{SIZE_PERCENT,p};} };
struct Theme{ float hue=197,radius=9,spacing=10,fontScale=1.f,winOpacity=1.f; bool dark=true,shadows=true,grid=true; float baseFont=13,titleH=30;
uint32_t deskA,deskB,glow,surface,topbar,border,borderActive,text,textDim,accent,accentSoft,accentText,field,fieldBorder,taskbar,taskText,danger,success,warning,info;
void rebuild(){ accent=hsl(hue,92,dark?62:48); accentText=isLight(accent)?rgba(10,14,20):rgba(255,255,255); accentSoft=withA(accent,dark?46:36);
if(dark){ deskA=hsl(hue,46,9);deskB=hsl(hue+42,52,16);glow=withA(hsl(hue+20,90,55),26);surface=hsl(hue,16,13);topbar=hsl(hue,18,17);border=hsl(hue,14,26);borderActive=withA(accent,160);text=hsl(hue,20,92);textDim=hsl(hue,12,58);field=hsl(hue,18,9);fieldBorder=hsl(hue,14,30);taskbar=withA(hsl(hue,22,8),235);taskText=hsl(hue,15,70); }
else{ deskA=hsl(hue,42,88);deskB=hsl(hue+42,48,78);glow=withA(hsl(hue+20,90,60),30);surface=hsl(hue,30,97);topbar=hsl(hue,26,92);border=hsl(hue,18,78);borderActive=withA(accent,190);text=hsl(hue,25,14);textDim=hsl(hue,12,44);field=hsl(hue,30,99);fieldBorder=hsl(hue,18,72);taskbar=withA(hsl(hue,26,94),235);taskText=hsl(hue,15,35); }
danger=hsl(4,85,dark?62:50);success=hsl(150,70,dark?48:38);warning=hsl(40,95,dark?58:46);info=hsl(210,90,dark?62:50); }
float fs(float m=1.f)const{ return baseFont*fontScale*m; } };
struct Listener{ uint32_t type; std::function<void(Event&)> fn; bool capture; };
class Component:public std::enable_shared_from_this<Component>{ public:
Application*app=nullptr;
ComponentWeak parent;
uint32_t id=0; std::string name;
float x=0,y=0,w=0,h=0,minW=0,minH=0,maxW=1e9f,maxH=1e9f; SizeSpec sw,sh; float mL=0,mT=0,mR=0,mB=0,opacity=1;
int zIndex=0,dock=4; bool visible=true,enabled=true,interactive=true,focusable=false,hovered=false,pressed=false,focused=false; float hoverT=0;
std::vector<Listener> listeners;
virtual ~Component()=default;
CUI_ROOT_TYPE(T_COMPONENT)
virtual void initialize(){} virtual void update(float dt); virtual void draw(Canvas2D&ctx){(void)ctx;}
virtual void measure(float aw,float ah,float&ow,float&oh); virtual void arrange(float ax,float ay,float aw,float ah);
virtual bool hitTest(float lx,float ly){ return lx>=0&&ly>=0&&lx<w&&ly<h; }
virtual void onEvent(Event&e){(void)e;} virtual const char*cursor()const{ return "default"; }
void addEventListener(uint32_t t,std::function<void(Event&)>fn,bool capture=false){ listeners.push_back({t,std::move(fn),capture}); }
ComponentPtr self(){ return weak_from_this().lock(); }
ComponentPtr parentPtr()const{ return parent.lock(); }
void markDirty(); void markSubtreeDirty(); void absolute(float&ax,float&ay)const; WindowPtr window()const;
void setEnabled(bool e){ enabled=e; interactive=e; markDirty(); }
void setZ(int z);
};
template<class T> std::shared_ptr<T> cui_cast(const ComponentPtr& p){
return (p&&p->isType(T::kType))?std::static_pointer_cast<T>(p):nullptr;
}
class Container:public Component{ public:
uint32_t layout=LAYOUT_STACK_V; float padL=0,padT=0,padR=0,padB=0,gap=0; uint32_t align=ALIGN_STRETCH;
bool panel=false; uint32_t panelColor=0; float panelRadius=-1;
bool subtreeDirty=true;
bool orderDirty=true; std::vector<ComponentPtr> drawOrder;
std::vector<ComponentPtr> children;
CUI_TYPE(T_CONTAINER,Component)
void add(const ComponentPtr& c);
ComponentPtr remove(Component* c);
void measure(float,float,float&,float&)override; void arrange(float,float,float,float)override; void draw(Canvas2D&)override;
virtual ComponentPtr hitChild(float lx,float ly,std::vector<ComponentPtr>&chain);
void relayout(){ markSubtreeDirty(); arrange(x,y,w,h); markDirty(); } void drawChildren(Canvas2D&ctx);
void invalidateOrder(){ orderDirty=true; }
const std::vector<ComponentPtr>& orderedChildren();
};
float textWidth(Application*, const std::string&, float, bool);
void drawText(Canvas2D&, Application*, const std::string&, float, float, float, uint32_t, int=0, bool=false);
std::string elideText(Application*, const std::string&, float, bool, float);
class Dot:public Component{ public: uint32_t color=0; CUI_TYPE(T_DOT,Component)
Dot(){ sw=SizeSpec::fixed(10); sh=SizeSpec::fixed(10); interactive=false; } void draw(Canvas2D&)override; };
class Label:public Component{ public: std::string text; float sizeMult=1; bool bold=false; int align=0,role=0; CUI_TYPE(T_LABEL,Component)
Label(const std::string&t=""):text(t){ interactive=false; } void measure(float,float,float&,float&)override; void draw(Canvas2D&)override; uint32_t color()const; };
class Button:public Component{ public: std::string text; int variant=0; std::function<void()>onClick; CUI_TYPE(T_BUTTON,Component)
Button(const std::string&t="",int v=0):text(t),variant(v){ focusable=true; }
void measure(float,float,float&,float&)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "pointer";} void fire(); };
class Swatch:public Component{ public: uint32_t color=0; bool selected=false; std::function<void()>onPick; CUI_TYPE(T_SWATCH,Component)
Swatch(){ sw=SizeSpec::fixed(22); sh=SizeSpec::fixed(22); focusable=true; } void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "pointer";} };
class TextInput:public Component{ public: std::string value,placeholder; size_t caret=0,anchor=0; float scrollX=0; bool password=false;
std::function<void(const std::string&)>onChange; std::vector<std::string>undo;
bool hdrag=false,hscrollActive=false; float hdragX=0,hdragScroll=0;
ClipRect clipRect;
CUI_TYPE(T_TEXTINPUT,Component)
TextInput(const std::string&ph=""):placeholder(ph){ focusable=true; }
void measure(float,float,float&,float&)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "text";}
void pushUndo(); void doUndo(); void insertText(const std::string&); void deleteSelection(); bool hasSelection()const{return caret!=anchor;}
std::string selection()const; void selectAll(){anchor=0;caret=value.size();markDirty();} float caretPx()const; size_t indexAt(float)const; void ensureCaretVisible(); void copySelection(bool);
float maxScrollX()const; };
class TextArea:public Component{ public: std::string value; size_t caret=0,anchor=0; float scrollX=0,scrollY=0; std::vector<std::string>undo; std::vector<size_t>lineStarts;
bool tdrag=false,tscrollActive=false; float tdragY=0,tdragScroll=0;
ClipRect clipRect;
CUI_TYPE(T_TEXTAREA,Component) TextArea(const std::string&v=""):value(v){ focusable=true; sh=SizeSpec::fixed(110); }
void measure(float,float,float&,float&)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "text";}
void rebuildLines(); void pushUndo(); void doUndo(); void insertText(const std::string&); void deleteSelection(); bool hasSelection()const{return caret!=anchor;}
std::string selection()const; void selectAll(){anchor=0;caret=value.size();markDirty();} void lineCol(size_t,size_t&,size_t&)const; size_t indexFromLineCol(size_t,size_t)const;
float contentH()const; void ensureCaretVisible(); void copySelection(bool); };
class CheckBox:public Component{ public: std::string text; bool checked=false; std::function<void(bool)>onToggle; CUI_TYPE(T_CHECKBOX,Component)
CheckBox(const std::string&t="",bool c=false):text(t),checked(c){ focusable=true; }
void measure(float,float,float&,float&)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "pointer";} void toggle(); };
class RadioButton:public Component{ public: std::string text; bool selected=false; int value=0; std::weak_ptr<RadioGroup> group; CUI_TYPE(T_RADIO,Component)
RadioButton(const std::string&t=""):text(t){ focusable=true; } void measure(float,float,float&,float&)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "pointer";} };
class RadioGroup:public Container{ public: int selected=0; std::function<void(int)>onChange; CUI_TYPE(T_RADIOGROUP,Container)
RadioGroup(){ gap=6; interactive=false; } RadioButton*addRadio(const std::string&,int); void select(int,bool); };
class Slider:public Component{ public: float minV=0,maxV=100,step=1,value=50; bool dragging=false; std::function<void(float)>onInput,onChange; CUI_TYPE(T_SLIDER,Component)
Slider(float mn,float mx,float st,float v):minV(mn),maxV(mx),step(st),value(v){ focusable=true; }
void measure(float,float,float&,float&)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "ew-resize";}
void setFromX(float,bool); void setValue(float,bool,bool=true); };
class Toggle:public Component{ public: std::string text; bool checked=false; float knobT=0; std::function<void(bool)>onToggle; CUI_TYPE(T_TOGGLE,Component)
Toggle(const std::string&t="",bool c=false):text(t),checked(c),knobT(c?1.f:0.f){ focusable=true; }
void measure(float,float,float&,float&)override; void update(float)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "pointer";} void toggle(); };
class ProgressBar:public Component{ public: float value=0.5; CUI_TYPE(T_PROGRESS,Component) ProgressBar(){ interactive=false; sh=SizeSpec::fixed(8); } void draw(Canvas2D&)override; };
class ImageComp:public Component{ public: std::unique_ptr<uint32_t[]> pixels; int pw=0,ph=0; CUI_TYPE(T_IMAGE,Component)
void setPixels(int,int); void draw(Canvas2D&)override; };
struct PadPoint{float x,y;}; struct PadStroke{std::vector<PadPoint>pts;uint32_t color;float width;};
class CanvasPad:public Component{ public: std::unique_ptr<Canvas2D> buf; int bufW=0,bufH=0; float dpr=1; std::vector<PadStroke>strokes; uint32_t brushColor=0; float brushSize=4; bool drawing=false;
CUI_TYPE(T_CANVASPAD,Component) CanvasPad(){ focusable=true; sh=SizeSpec::fill(); }
void arrange(float,float,float,float)override; void draw(Canvas2D&)override; void onEvent(Event&)override; const char*cursor()const override{return "crosshair";}
void replay(); void undo(); void clear(); void segment(float,float,float,float); };
struct LogEntry{std::string type,target;uint32_t time,cat;};
class LogPanel:public Component{ public: ClipRect clipRect; CUI_TYPE(T_LOG,Component) LogPanel(){ interactive=false; sh=SizeSpec::fill(); } void initialize()override; void draw(Canvas2D&)override; };
class ScrollView:public Container{ public:
std::unique_ptr<Canvas2D> buf; int bufW=0,bufH=0; float scrollY=0,contentH=0;
bool dragging=false; float dragY=0,dragScroll=0;
bool pressArmed=false, scrollActive=false; float pressY=0, pressScroll=0;
CUI_TYPE(T_SCROLLVIEW,Container)
ScrollView(){ layout=LAYOUT_STACK_V; interactive=true; sh=SizeSpec::fill(); }
void arrange(float,float,float,float)override; ComponentPtr hitChild(float,float,std::vector<ComponentPtr>&)override;
void draw(Canvas2D&)override; void onEvent(Event&)override; float maxScroll()const{ return std::max(0.f,contentH-h); } };
class TopBar:public Container{ public: CUI_TYPE(T_TOPBAR,Container) TopBar(){ layout=LAYOUT_STACK_H; align=ALIGN_CENTER; interactive=false; } };
class Frame:public Container{ public: std::unique_ptr<Canvas2D> buf; int bufW=0,bufH=0;
bool fullRedraw=true; DirtyRect dirtyRect;
CUI_TYPE(T_FRAME,Container) Frame(){ interactive=true; }
void arrange(float,float,float,float)override; void renderContent(); };
class TopBarButton:public Button{ public: int action=0; WindowWeak win; CUI_TYPE(T_BUTTON,Button)
TopBarButton(int a):Button("",3),action(a){ sw=SizeSpec::fixed(26); sh=SizeSpec::fixed(20); focusable=false; } void draw(Canvas2D&)override; void onEvent(Event&)override; };
class Window:public Container{ public: std::string title;
bool resizable=true,movable=true,minimizable=true,maximizable=true,closable=true,maximized=false,minimized=false,active=false,closing=false;
bool fullRedraw=true; bool forceLayout=false; float lastDpr=0;
Rect normalRect; TopBarPtr topbar; FramePtr frame; std::unique_ptr<Canvas2D> buf; int bufW=0,bufH=0;
bool dirty=true,layoutDirty=true; float animT=0; static constexpr int M=32;
uint32_t texVer=0; DirtyRect dirtyRect; int upX=0,upY=0,upW=0,upH=0;
CUI_TYPE(T_WINDOW,Container)
Window(const std::string&t="Window");
void arrange(float,float,float,float)override; void render(); void buildDecorations();
bool hitTestBody(float lx,float ly)const;
};
struct TaskHit{ Rect r; WindowWeak win; bool plus; };
class Application{ public:
int W=0,H=0; float dpr=1; int taskbarH=34; bool inited=false;
std::unique_ptr<Canvas2D> front,wall,measureCtx,taskbar;
int pw=0,ph=0,tbW=0,tbH=0; uint32_t seq=0,wallVer=0,taskbarVer=0;
bool taskbarDirty=true,textRectsDirty=true;
Theme theme; std::unique_ptr<Font> font;
std::unordered_map<std::string,float> textCache;
std::string sceneJson;
std::vector<WindowPtr> windows; WindowWeak activeWin;
ComponentWeak focused,hovered,capture,downComp;
std::vector<InputEvent>queue; std::vector<TaskHit>taskHits; std::vector<LogEntry>log;
std::vector<std::weak_ptr<LogPanel>>logs; std::string clipboard;
WindowWeak dragWin; int dragMode=0,resizeEdges=0; Rect dragStartRect; float dragStartX=0,dragStartY=0,downX=0,downY=0; uint32_t downTime=0,lastClickTime=0; float lastClickX=0,lastClickY=0;
bool renderDirty=true,wallDirty=true; uint32_t nowMs=0,lastTick=0; int caretPhase=-1,renderCount=0,fps=0,fpsCount=0; uint32_t fpsStart=0,nextId=1; std::string lastCursor;
std::weak_ptr<ImageComp> demoImage;
Application()=default;
~Application(){ shutdown(); }
void init(int,int,float); void resize(int,int,float); void shutdown(); uint32_t tick(uint32_t);
void pushRaw(const InputEvent&ev){ queue.push_back(ev); } void loadFont(const unsigned char*,size_t);
bool hasFont()const{ return font!=nullptr; }
float deskH()const{ return (float)(H-taskbarH); }
float clampX(float x,float w)const{ if(w<=W)return clampf(x,0.f,(float)W-w); return clampf(x,(float)W-w,0.f); }
float clampY(float y,float h)const{ float dh=deskH(); if(h<=dh)return clampf(y,0.f,dh-h); return clampf(y,dh-h,0.f); }
void invalidateChrome(){ taskbarDirty=true; textRectsDirty=true; renderDirty=true; }
WindowPtr createWindow(const std::string&,float,float,float,float); void closeWindow(const WindowPtr&);
void raise(WindowPtr win);
void windowAction(const WindowPtr&,int);
void spawnScratch(); void rebuildWallpaper(); void renderTaskbar(); void themeChanged(); void regenerateDemoImage(); void publishTextRects(); void publishScene();
void repaint(); void composeSnapshot();
float measure(const std::string&,float,bool); float cachedMeasure(const std::string&,float,bool);
void handleRaw(const InputEvent&); void pointerDown(const InputEvent&); void pointerMove(const InputEvent&); void pointerUp(const InputEvent&); void wheel(const InputEvent&);
void keyDown(const InputEvent&); void keyUp(const InputEvent&); void charInput(const InputEvent&); void pasteText(const std::string&);
void updateHover(float,float); void setFocused(const ComponentPtr&); void cycleFocus(bool); void collectFocusables(const ComponentPtr&,std::vector<ComponentPtr>&);
ComponentPtr hitWindow(float,float,WindowPtr&,std::vector<ComponentPtr>&); int gripMask(Window*,float,float)const; const char*gripCursor(int)const; void setCursor(const char*);
void dispatch(uint32_t,const ComponentPtr&,const std::function<void(Event&)>&); void logEvent(uint32_t,Component*); void sound(const char*);
void markAllDirty();
void updateTree(const ComponentPtr&,float); void drawTree(Canvas2D&,const ComponentPtr&); void render(); void drawTaskbar(Canvas2D&);
};
} // namespace cui
#endif // CANVASUI_CORE_HPP
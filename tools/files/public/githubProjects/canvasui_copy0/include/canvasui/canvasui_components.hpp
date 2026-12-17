// ./include/canvasui/canvasui_components.hpp
#ifndef CANVASUI_COMPONENTS_HPP
#define CANVASUI_COMPONENTS_HPP
#include "canvasui_core.hpp"
namespace cui {
// ---------------------------------------------------------------------------
// Text helpers (cached measurement lives here so widgets can use it directly).
// ---------------------------------------------------------------------------
inline float Application::cachedMeasure(const std::string&text,float size,bool bold){
if(!font||!measureCtx){ float adv=0; for(size_t i=0;i<text.size();){ uint32_t cp=decodeCp(text,i); adv+=(cp==0x20?0.30f:0.55f); } return adv*size; }
char suffix[16]; snprintf(suffix,sizeof(suffix),"|%d|%c",(int)(size*8.f),bold?'B':'N');
std::string k; k.reserve(text.size()+16); k.assign(text); k.append(suffix);
auto it=textCache.find(k); if(it!=textCache.end())return it->second;
TextStyle st; st.font_size=size; st.font_weight=bold?700:400;
float w=measureCtx->measure_text(text.c_str(),st);
if(textCache.size()>=4096)textCache.clear();
textCache.emplace(std::move(k),w);
return w;
}
inline float textWidth(Application*app,const std::string&text,float size,bool bold){
if(app)return app->cachedMeasure(text,size,bold);
float adv=0; for(size_t i=0;i<text.size();){ uint32_t cp=decodeCp(text,i); adv+=(cp==0x20?0.30f:0.55f); } return adv*size;
}
inline void drawText(Canvas2D&ctx,Application*app,const std::string&text,float x,float y,float size,uint32_t color,int align,bool bold){
if(text.empty()||(color>>24)==0||!app||!app->font)return;
TextStyle st; st.font_size=size; st.font_weight=bold?700:400;
st.anchor = align==1?TextAnchor::Middle:(align==2?TextAnchor::End:TextAnchor::Start);
ctx.font(app->font.get()); ctx.fill_style(color); ctx.fill_text(text.c_str(),x,y,st); }
inline std::string elideText(Application*app,const std::string&text,float size,bool bold,float maxW){
if(maxW<=0)return ""; if(textWidth(app,text,size,bold)<=maxW)return text; std::string t=text;
while(!t.empty()&&textWidth(app,t+"...",size,bold)>maxW)t.erase(prevCp(t,t.size())); return t.empty()?"":t+"..."; }
// ---------------------------------------------------------------------------
// Component & Container
// ---------------------------------------------------------------------------
inline void Component::update(float dt){ float target=(hovered&&enabled)?1.f:0.f,d=target-hoverT;
if(std::fabs(d)>0.001f){ hoverT+=clampf(d,-dt*9.f,dt*9.f); markDirty(); } else hoverT=target; }
inline void Component::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=w; oh=h; }
inline void Component::arrange(float ax,float ay,float aw,float ah){
float nw=clampf(aw,minW,maxW),nh=clampf(ah,minH,maxH);
bool changed=(ax!=x||ay!=y||nw!=w||nh!=h);
x=ax;y=ay;w=nw;h=nh;
if(changed&&app){
app->textRectsDirty=true;
if(auto win=window()){ if(win->frame)win->frame->fullRedraw=true; win->dirty=true; }
}
}
inline void Component::setZ(int z){ zIndex=z; if(auto p=parentPtr()) if(p->isType(T_CONTAINER))((Container*)p.get())->invalidateOrder(); markDirty(); }
inline void Component::absolute(float&ax,float&ay)const{
ax=x; ay=y;
for(ComponentPtr p=parent.lock(); p; p=p->parentPtr()){
ax+=p->x; ay+=p->y;
if(p->isType(T_SCROLLVIEW)) ay-=((ScrollView*)p.get())->scrollY;
}
}
inline WindowPtr Component::window()const{
if(isType(T_WINDOW)){
auto s=const_cast<Component*>(this)->weak_from_this().lock();
if(s)return std::static_pointer_cast<Window>(s);
}
for(ComponentPtr p=parent.lock(); p; p=p->parentPtr())
if(p->isType(T_WINDOW))return std::static_pointer_cast<Window>(p);
return nullptr;
}
inline void Component::markDirty(){
Frame*fr=nullptr; WindowPtr win;
for(ComponentPtr p=weak_from_this().lock(); p; p=p->parentPtr()){
if(p->isType(T_CONTAINER))((Container*)p.get())->subtreeDirty=true;
if(p->isType(T_FRAME))fr=(Frame*)p.get();
if(p->isType(T_WINDOW)){ win=std::static_pointer_cast<Window>(p); break; }
}
if(win){
win->dirty=true;
float ax,ay; absolute(ax,ay);
float wx,wy; win->absolute(wx,wy);
win->dirtyRect.add(ax-wx,ay-wy,w,h,12.f);
if(fr){ float fx,fy; fr->absolute(fx,fy); fr->dirtyRect.add(ax-fx,ay-fy,w,h,12.f); }
}
if(app)app->renderDirty=true;
}
inline void Component::markSubtreeDirty(){
markDirty();
if(isType(T_CONTAINER))for(auto&ch:((Container*)this)->children)ch->markSubtreeDirty();
}
inline void bindApp(Component*c,Application*a){ if(!c)return; c->app=a;
if(c->isType(T_WINDOW)){ Window*w=(Window*)c; if(w->topbar)bindApp(w->topbar.get(),a); if(w->frame)bindApp(w->frame.get(),a); }
if(c->isType(T_CONTAINER))for(auto&ch:((Container*)c)->children)bindApp(ch.get(),a); }
inline void Container::add(const ComponentPtr& c){ if(!c)return;
c->parent=weak_from_this(); bindApp(c.get(),app); children.push_back(c); orderDirty=true; c->initialize(); markDirty(); if(auto w=window())w->layoutDirty=true; }
inline ComponentPtr Container::remove(Component*c){ if(!c)return nullptr;
for(auto it=children.begin();it!=children.end();++it){ if(it->get()!=c)continue;
ComponentPtr held=*it; children.erase(it);
for(auto d=drawOrder.begin();d!=drawOrder.end();++d)if(d->get()==c){drawOrder.erase(d);break;}
orderDirty=true; held->parent.reset(); markDirty(); if(auto w=window())w->layoutDirty=true;
return held; }
return nullptr; }
inline const std::vector<ComponentPtr>& Container::orderedChildren(){
if(orderDirty){
drawOrder=children;
std::stable_sort(drawOrder.begin(),drawOrder.end(),[](const ComponentPtr&a,const ComponentPtr&b){return a->zIndex<b->zIndex;});
orderDirty=false;
}
return drawOrder;
}
inline void Container::measure(float aw,float ah,float&ow,float&oh){ float iw=0,ih=0,innerW=std::max(0.f,aw-padL-padR),innerH=std::max(0.f,ah-padT-padB);
if(layout==LAYOUT_STACK_V||layout==LAYOUT_STACK_H){ bool vert=layout==LAYOUT_STACK_V; float main=0,cross=0; int n=0;
for(auto&c:children){ if(!c->visible)continue; float cw=0,ch=0; c->measure(innerW,innerH,cw,ch); cw=clampf(cw,c->minW,c->maxW); ch=clampf(ch,c->minH,c->maxH);
float cm=vert?ch+c->mT+c->mB:cw+c->mL+c->mR, cc=vert?cw+c->mL+c->mR:ch+c->mT+c->mB; main+=cm; cross=std::max(cross,cc); ++n; }
if(n>1)main+=gap*(n-1); iw=vert?cross:main; ih=vert?main:cross; }
else if(layout==LAYOUT_DOCK){ for(auto&c:children){ if(!c->visible)continue; float cw=0,ch=0; c->measure(innerW,innerH,cw,ch);
if(c->dock==0||c->dock==1){iw+=cw;ih=std::max(ih,ch);} else if(c->dock==2||c->dock==3){ih+=ch;iw=std::max(iw,cw);} else {iw=std::max(iw,cw);ih=std::max(ih,ch);} } }
else { for(auto&c:children){ if(!c->visible)continue; float cw=0,ch=0; c->measure(innerW,innerH,cw,ch); iw=std::max(iw,c->x+cw); ih=std::max(ih,c->y+ch); } }
ow=iw+padL+padR; oh=ih+padT+padB; if(sw.kind==SIZE_FIXED)ow=sw.value; if(sh.kind==SIZE_FIXED)oh=sh.value; }
inline void Container::arrange(float ax,float ay,float aw,float ah){ Component::arrange(ax,ay,aw,ah);
float ix=padL,iy=padT,innerW=std::max(0.f,w-padL-padR),innerH=std::max(0.f,h-padT-padB);
if(layout==LAYOUT_STACK_V||layout==LAYOUT_STACK_H){ bool vert=layout==LAYOUT_STACK_V; float avail=vert?innerH:innerW,used=0,weights=0; int n=0;
std::vector<float>desired(children.size(),0);
for(size_t i=0;i<children.size();++i){ const ComponentPtr&c=children[i]; if(!c->visible)continue; float cw=0,ch=0; c->measure(innerW,innerH,cw,ch); cw=clampf(cw,c->minW,c->maxW); ch=clampf(ch,c->minH,c->maxH);
const SizeSpec&ms=vert?c->sh:c->sw; float m=vert?ch+c->mT+c->mB:cw+c->mL+c->mR;
if(ms.kind==SIZE_FIXED)m=ms.value+(vert?c->mT+c->mB:c->mL+c->mR);
else if(ms.kind==SIZE_PERCENT)m=avail*ms.value*.01f+(vert?c->mT+c->mB:c->mL+c->mR);
else if(ms.kind==SIZE_FILL){weights+=ms.value;m=vert?c->mT+c->mB:c->mL+c->mR;}
desired[i]=m; used+=m; ++n; }
if(n>1)used+=gap*(n-1); float remain=std::max(0.f,avail-used),pos=vert?iy:ix;
for(size_t i=0;i<children.size();++i){ const ComponentPtr&c=children[i]; if(!c->visible)continue;
const SizeSpec&ms=vert?c->sh:c->sw,&cs=vert?c->sw:c->sh; float m=desired[i];
if(ms.kind==SIZE_FILL&&weights>0)m+=remain*(ms.value/weights);
float crossAvail=vert?innerW:innerH,cw=0,ch=0; c->measure(innerW,innerH,cw,ch);
float cross=vert?clampf(cw,c->minW,c->maxW):clampf(ch,c->minH,c->maxH);
if(cs.kind==SIZE_FIXED)cross=cs.value;
else if(cs.kind==SIZE_FILL||align==ALIGN_STRETCH)cross=crossAvail-(vert?c->mL+c->mR:c->mT+c->mB);
else if(cs.kind==SIZE_PERCENT)cross=crossAvail*cs.value*.01f;
float crossPos=vert?ix:iy,slack=crossAvail-cross-(vert?c->mL+c->mR:c->mT+c->mB);
if(align==ALIGN_CENTER)crossPos+=slack*.5f; else if(align==ALIGN_END)crossPos+=slack;
if(vert)c->arrange(crossPos+c->mL,pos+c->mT,cross,m-c->mT-c->mB); else c->arrange(pos+c->mL,crossPos+c->mT,m-c->mL-c->mR,cross);
pos+=m+gap; } }
else if(layout==LAYOUT_DOCK){ float l=ix,t=iy,r=ix+innerW,b=iy+innerH;
for(auto&c:children){ if(!c->visible)continue; float cw=0,ch=0; c->measure(innerW,innerH,cw,ch);
if(c->sw.kind==SIZE_FIXED)cw=c->sw.value; if(c->sh.kind==SIZE_FIXED)ch=c->sh.value;
switch(c->dock){ case 0:c->arrange(l,t,cw,b-t);l+=cw+gap;break; case 1:c->arrange(r-cw,t,cw,b-t);r-=cw+gap;break;
case 2:c->arrange(l,t,r-l,ch);t+=ch+gap;break; case 3:c->arrange(l,b-ch,r-l,ch);b-=ch+gap;break;
default:c->arrange(l,t,std::max(0.f,r-l),std::max(0.f,b-t));break; } } }
else { for(auto&c:children){ if(!c->visible)continue; float cw=0,ch=0; c->measure(innerW,innerH,cw,ch);
if(c->sw.kind==SIZE_FIXED)cw=c->sw.value; else if(c->sw.kind==SIZE_PERCENT)cw=innerW*c->sw.value*.01f;
if(c->sh.kind==SIZE_FIXED)ch=c->sh.value; else if(c->sh.kind==SIZE_PERCENT)ch=innerH*c->sh.value*.01f;
c->arrange(ix+c->x,iy+c->y,cw,ch); } } }
inline void Container::drawChildren(Canvas2D&ctx){ for(auto&c:orderedChildren())if(c->visible)app->drawTree(ctx,c); }
inline void Container::draw(Canvas2D&ctx){ if(panel){ Shape2D s; roundRect(s,0.5f,0.5f,w-1,h-1,panelRadius>=0?panelRadius:app->theme.radius*.7f); paintShape(ctx,s,panelColor,app->theme.border,1.f); } drawChildren(ctx); }
inline ComponentPtr Container::hitChild(float lx,float ly,std::vector<ComponentPtr>&chain){
const auto& order=orderedChildren();
for(auto it=order.rbegin();it!=order.rend();++it){ const ComponentPtr&c=*it; if(!c->visible)continue; float cx=lx-c->x,cy=ly-c->y;
if(c->isType(T_CONTAINER)){
ComponentPtr hit=((Container*)c.get())->hitChild(cx,cy,chain);
if(hit){chain.push_back(c);return hit;}
// If no child was hit but the container itself is interactive and point is within bounds, return the container
if(c->interactive&&c->enabled&&c->hitTest(cx,cy)){chain.push_back(c);return c;}
} else if(c->interactive&&c->enabled&&c->hitTest(cx,cy)){ chain.push_back(c); return c; } }
return nullptr; }
// ---------------------------------------------------------------------------
// ScrollView
// ---------------------------------------------------------------------------
inline void ScrollView::arrange(float ax,float ay,float aw,float ah){ float viewportH=clampf(ah,minH,maxH); float mw=0,mh=0;
Container::measure(aw,100000.f,mw,mh); contentH=std::max(mh,viewportH);
Container::arrange(ax,ay,aw,contentH); h=viewportH;
float d=app?app->dpr:1.f; int nw=std::max(1,(int)std::ceil(w*d)),nh=std::max(1,(int)std::ceil(h*d));
if(!buf||bufW!=nw||bufH!=nh){ buf=std::make_unique<Canvas2D>(nw,nh); bufW=nw; bufH=nh; subtreeDirty=true; }
scrollY=clampf(scrollY,0.f,maxScroll()); }
inline ComponentPtr ScrollView::hitChild(float lx,float ly,std::vector<ComponentPtr>&chain){ return Container::hitChild(lx,ly+scrollY,chain); }
inline void ScrollView::draw(Canvas2D&ctx){ if(!buf||!app)return; const Theme&t=app->theme;
if(subtreeDirty){ Canvas2D&b=*buf; b.setTransform(app->dpr,0,0,app->dpr,0,0); b.clear(0); b.save(); b.translate(0,-scrollY);
for(auto&c:orderedChildren()){ if(!c->visible)continue; if(c->y+c->h < scrollY-4.f || c->y > scrollY+h+4.f) continue; app->drawTree(b,c); }
b.restore(); subtreeDirty=false; }
ctx.image_smoothing_enabled(false); ctx.draw_pixels(buf->get_buffer(),bufW,bufH,0,0,w,h); ctx.image_smoothing_enabled(true);
float ms=maxScroll(); if(ms>0.5f){ float trackH=h-4,thumbH=std::max(24.f,trackH*h/contentH),ty=2+(trackH-thumbH)*(scrollY/ms);
Shape2D tr; roundRect(tr,w-7,2,5,trackH,2.5f); paintShape(ctx,tr,withA(t.border,80),0);
Shape2D th; roundRect(th,w-7,ty,5,thumbH,2.5f); paintShape(ctx,th,withA(t.accent,190),0); } }
inline void ScrollView::onEvent(Event&e){
switch(e.type){
case EV_WHEEL: if(maxScroll()>0.5f){ scrollY=clampf(scrollY+e.dy,0.f,maxScroll()); markDirty(); app->textRectsDirty=true; e.preventDefault(); app->dispatch(EV_SCROLL,self(),[](Event&){}); } break;
case EV_POINTER_DOWN: pressArmed=true; scrollActive=false; pressY=e.localY; pressScroll=scrollY; break;
case EV_POINTER_MOVE: {
if(!pressArmed)break; float dy=e.localY-pressY;
if(!scrollActive){
if(std::fabs(dy)<6.f)break;
if(maxScroll()<=0.5f){pressArmed=false;break;}
scrollActive=true;
if(auto dc=app->downComp.lock(); dc&&dc.get()!=this){ dc->pressed=false; dc->markDirty(); }
app->downComp.reset(); app->capture=self();
}
scrollY=clampf(pressScroll-dy,0.f,maxScroll()); markDirty(); app->textRectsDirty=true; e.stopPropagation(); break; }
case EV_POINTER_UP: if(scrollActive)e.stopPropagation(); pressArmed=false; scrollActive=false; dragging=false; break;
case EV_KEY_DOWN: if(e.keyCode==K_DOWN){scrollY=clampf(scrollY+40,0.f,maxScroll());markDirty();app->textRectsDirty=true;} else if(e.keyCode==K_UP){scrollY=clampf(scrollY-40,0.f,maxScroll());markDirty();app->textRectsDirty=true;} break;
} }
// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------
inline void Dot::draw(Canvas2D&ctx){ Shape2D s; s.mt(w*.5f,0).at(w*.5f,h*.5f,std::min(w,h)*.5f,0,6.2832f,false).close(); paintShape(ctx,s,color?color:app->theme.accent,0); }
inline uint32_t Label::color()const{ const Theme&t=app->theme; switch(role){case 1:return t.textDim;case 2:return t.accent;case 3:return t.danger;case 4:return t.success;case 5:return t.warning;default:return t.text;} }
inline void Label::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=textWidth(app,text,app->theme.fs(sizeMult),bold); oh=app->theme.fs(sizeMult)*1.3f; }
inline void Label::draw(Canvas2D&ctx){ float size=app->theme.fs(sizeMult); std::string t=elideText(app,text,size,bold,w);
float bx=align==1?w*.5f:(align==2?w:0.f); drawText(ctx,app,t,bx,h*.5f+size*.36f,size,color(),align,bold); }
inline void Button::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=textWidth(app,text,app->theme.fs(),true)+26; oh=30; }
inline void Button::draw(Canvas2D&ctx){ const Theme&t=app->theme; uint32_t bg,fg,bd;
switch(variant){ case 1:bg=t.accent;fg=t.accentText;bd=t.accent;break; case 2:bg=withA(t.danger,34);fg=t.danger;bd=withA(t.danger,130);break;
case 3:bg=rgba(0,0,0,0);fg=t.textDim;bd=rgba(0,0,0,0);break; default:bg=t.field;fg=t.text;bd=t.fieldBorder;break; }
if(!enabled){bg=withA(bg,60);fg=withA(fg,90);bd=withA(bd,60);}
else{ bg=mixc(bg,variant==1?mixc(t.accent,rgba(255,255,255),.18f):t.accentSoft,hoverT*(variant==1?1.f:.6f)); if(variant==3)fg=mixc(fg,t.text,hoverT); }
float oy=pressed?1.f:0.f; Shape2D s; roundRect(s,0.5f,0.5f+oy,w-1,h-1,t.radius*.7f); paintShape(ctx,s,bg,bd,1.f);
if(focused){ Shape2D f; roundRect(f,-2,-2+oy,w+4,h+4,t.radius*.7f+2); paintShape(ctx,f,0,withA(t.accent,130),1.5f); }
drawText(ctx,app,elideText(app,text,t.fs(),true,w-10),w*.5f,h*.5f+oy+t.fs()*.36f,t.fs(),fg,1,true); }
inline void Button::fire(){ if(!enabled)return; app->sound("click"); if(onClick)onClick(); }
inline void Button::onEvent(Event&e){ switch(e.type){ case EV_POINTER_DOWN:pressed=true;markDirty();break; case EV_POINTER_UP:pressed=false;markDirty();break;
case EV_CLICK:fire();break; case EV_KEY_DOWN:if(e.keyCode==K_ENTER||e.keyCode==K_SPACE){e.preventDefault();fire();}break; } }
inline void Swatch::draw(Canvas2D&ctx){ Shape2D s; roundRect(s,1,1,w-2,h-2,5); paintShape(ctx,s,color,selected?app->theme.text:app->theme.border,selected?2.f:1.f); }
inline void Swatch::onEvent(Event&e){ if(e.type==EV_CLICK||(e.type==EV_KEY_DOWN&&(e.keyCode==K_ENTER||e.keyCode==K_SPACE))){ app->sound("click"); if(onPick)onPick(); } }
inline void TextInput::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=180; oh=30; }
inline float TextInput::maxScrollX()const{ return std::max(0.f, textWidth(app,value,app?app->theme.fs():13.f,false) - (w-12.f)); }
inline void TextInput::pushUndo(){ undo.push_back(value); if(undo.size()>60)undo.erase(undo.begin()); }
inline void TextInput::doUndo(){ if(undo.empty())return; value=undo.back(); undo.pop_back(); caret=std::min(caret,value.size()); anchor=caret; markDirty(); }
inline std::string TextInput::selection()const{ size_t a=std::min(caret,anchor),b=std::max(caret,anchor); return value.substr(a,b-a); }
inline void TextInput::deleteSelection(){ if(!hasSelection())return; size_t a=std::min(caret,anchor),b=std::max(caret,anchor); value.erase(a,b-a); caret=anchor=a; }
inline void TextInput::insertText(const std::string&t){ pushUndo(); deleteSelection(); value.insert(caret,t); caret+=t.size(); anchor=caret; ensureCaretVisible(); markDirty(); app->dispatch(EV_INPUT,self(),[](Event&){}); }
inline float TextInput::caretPx()const{ return textWidth(app,value.substr(0,caret),app->theme.fs(),false); }
inline size_t TextInput::indexAt(float px)const{ float target=scrollX+px-6; size_t i=0; float prev=0;
while(i<value.size()){ size_t n=nextCp(value,i); float wpx=textWidth(app,value.substr(0,n),app->theme.fs(),false);
if(wpx>target)return (target-prev<wpx-target)?i:n; prev=wpx; i=n; } return value.size(); }
inline void TextInput::ensureCaretVisible(){ float cx=caretPx(); if(cx-scrollX>w-14)scrollX=cx-(w-14); if(cx-scrollX<4)scrollX=std::max(0.f,cx-4); scrollX=clampf(scrollX,0.f,maxScrollX()); }
inline void TextInput::copySelection(bool cut){ if(!hasSelection())return; std::string sel=selection(); app->clipboard=sel;
ag_ext_fire(ag_ext::main,"canvasui_clipboard_write",sel.c_str()); if(cut){pushUndo();deleteSelection();markDirty();} }
inline void TextInput::draw(Canvas2D&ctx){ const Theme&t=app->theme; Shape2D s; roundRect(s,0.5f,0.5f,w-1,h-1,t.radius*.6f);
paintShape(ctx,s,t.field,focused?t.accent:t.fieldBorder,focused?1.5f:1.f);
float size=t.fs(),baseY=h*.5f+size*.36f,x0=6,avail=w-12; std::string shown=password?std::string(value.size(),'*'):value;
clipRect.begin(ctx,w,h,t.radius*.6f);
size_t start=0; while(start<shown.size()&&textWidth(app,shown.substr(0,nextCp(shown,start)),size,false)<scrollX)start=nextCp(shown,start);
size_t end=start; while(end<shown.size()){ size_t n=nextCp(shown,end); if(textWidth(app,shown.substr(0,n),size,false)-scrollX>avail)break; end=n; }
float startPx=textWidth(app,shown.substr(0,start),size,false);
auto px=[&](size_t i){ return x0+textWidth(app,shown.substr(0,i),size,false)-scrollX; };
if(hasSelection()){ size_t a=std::min(caret,anchor),b=std::max(caret,anchor); float ax=clampf(px(a),x0,x0+avail),bx=clampf(px(b),x0,x0+avail);
if(bx>ax){ Shape2D r; r.mt(ax,5).lt(bx,5).lt(bx,h-5).lt(ax,h-5).close(); paintShape(ctx,r,t.accentSoft,0); } }
if(shown.empty())drawText(ctx,app,elideText(app,placeholder,size,false,avail),x0,baseY,size,withA(t.textDim,focused?200:140));
else drawText(ctx,app,shown.substr(start,end-start),x0+startPx-scrollX,baseY,size,t.text);
if(focused&&app->caretPhase==0){ float cx=clampf(px(caret),x0,x0+avail); Shape2D c; c.mt(cx,6).lt(cx,h-6); paintShape(ctx,c,0,t.accent,1.5f); }
clipRect.end(ctx); }
inline void TextInput::onEvent(Event&e){ bool ctrl=(e.modifiers&(MOD_CTRL|MOD_META))!=0;
switch(e.type){
case EV_POINTER_DOWN: caret=indexAt(e.localX); if(!(e.modifiers&MOD_SHIFT))anchor=caret; markDirty();
if(e.pointerType==1){ hdrag=true; hscrollActive=false; hdragX=e.localX; hdragScroll=scrollX; } break;
case EV_POINTER_MOVE:
if(e.pointerType==1&&hdrag){ float dx=e.localX-hdragX;
if(!hscrollActive){ if(std::fabs(dx)<6.f)break; if(maxScrollX()<=0.5f){hdrag=false;break;} hscrollActive=true; }
scrollX=clampf(hdragScroll-dx,0.f,maxScrollX()); ensureCaretVisible(); markDirty(); e.stopPropagation(); e.preventDefault(); break; }
if(pressed){ caret=indexAt(e.localX); ensureCaretVisible(); markDirty(); } break;
case EV_POINTER_UP: hdrag=false; hscrollActive=false; break;
case EV_CHAR: if(!ctrl&&e.codePoint>=32){std::string s;encodeCp(e.codePoint,s);insertText(s);e.preventDefault();} break;
case EV_PASTE: insertText(app->clipboard); break;
case EV_KEY_DOWN:{ uint32_t k=e.keyCode;
if(ctrl&&k==K_A){selectAll();e.preventDefault();}
else if(ctrl&&k==K_C){copySelection(false);e.preventDefault();}
else if(ctrl&&k==K_X){copySelection(true);e.preventDefault();}
else if(ctrl&&k==K_Z){doUndo();e.preventDefault();}
else if(k==K_LEFT){ if(caret>0)caret=prevCp(value,caret); if(!(e.modifiers&MOD_SHIFT))anchor=caret; ensureCaretVisible();markDirty();e.preventDefault(); }
else if(k==K_RIGHT){ if(caret<value.size())caret=nextCp(value,caret); if(!(e.modifiers&MOD_SHIFT))anchor=caret; ensureCaretVisible();markDirty();e.preventDefault(); }
else if(k==K_HOME){caret=0;if(!(e.modifiers&MOD_SHIFT))anchor=0;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_END){caret=value.size();if(!(e.modifiers&MOD_SHIFT))anchor=caret;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_BACKSPACE){ pushUndo(); if(hasSelection())deleteSelection(); else if(caret>0){size_t p=prevCp(value,caret);value.erase(p,caret-p);caret=anchor=p;} ensureCaretVisible();markDirty();e.preventDefault(); }
else if(k==K_DELETE){ pushUndo(); if(hasSelection())deleteSelection(); else if(caret<value.size())value.erase(caret,nextCp(value,caret)-caret); anchor=caret;markDirty();e.preventDefault(); }
else if(k==K_ENTER){ app->dispatch(EV_CHANGE,self(),[](Event&){}); if(onChange)onChange(value); app->sound("toggle"); e.preventDefault(); }
break; } } }
inline void TextArea::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=240; oh=110; }
inline void TextArea::rebuildLines(){ lineStarts.clear(); lineStarts.push_back(0); for(size_t i=0;i<value.size();++i)if(value[i]=='\n')lineStarts.push_back(i+1); }
inline void TextArea::pushUndo(){ undo.push_back(value); if(undo.size()>60)undo.erase(undo.begin()); }
inline void TextArea::doUndo(){ if(undo.empty())return; value=undo.back(); undo.pop_back(); rebuildLines(); caret=std::min(caret,value.size()); anchor=caret; markDirty(); }
inline std::string TextArea::selection()const{ size_t a=std::min(caret,anchor),b=std::max(caret,anchor); return value.substr(a,b-a); }
inline void TextArea::deleteSelection(){ if(!hasSelection())return; size_t a=std::min(caret,anchor),b=std::max(caret,anchor); value.erase(a,b-a); caret=anchor=a; rebuildLines(); }
inline void TextArea::insertText(const std::string&t){ pushUndo(); deleteSelection(); value.insert(caret,t); caret+=t.size(); anchor=caret; rebuildLines(); ensureCaretVisible(); markDirty(); app->dispatch(EV_INPUT,self(),[](Event&){}); }
inline void TextArea::lineCol(size_t idx,size_t&line,size_t&col)const{ line=0; for(size_t i=0;i<lineStarts.size();++i)if(lineStarts[i]<=idx)line=i;else break; col=idx-lineStarts[line]; }
inline size_t TextArea::indexFromLineCol(size_t line,size_t col)const{ if(lineStarts.empty())return 0; line=std::min(line,lineStarts.size()-1);
size_t start=lineStarts[line],end=(line+1<lineStarts.size())?lineStarts[line+1]-1:value.size(),i=start;
while(i<end&&col>0){ i=nextCp(value,i); if(i>end){i=end;break;} --col; } return std::min(i,end); }
inline float TextArea::contentH()const{ return (float)std::max<size_t>(1,lineStarts.size())*(app->theme.fs()*1.5f)+10; }
inline void TextArea::ensureCaretVisible(){ if(lineStarts.empty())rebuildLines(); size_t line,col; lineCol(caret,line,col); float lh=app->theme.fs()*1.5f,cy=5+line*lh;
if(cy-scrollY>h-lh-6)scrollY=cy-(h-lh-6); if(cy-scrollY<4)scrollY=std::max(0.f,cy-4);
float cx=textWidth(app,value.substr(lineStarts[line],col),app->theme.fs(),false);
if(cx-scrollX>w-20)scrollX=cx-(w-20); if(cx-scrollX<4)scrollX=std::max(0.f,cx-4); scrollY=clampf(scrollY,0.f,std::max(0.f,contentH()-h)); }
inline void TextArea::copySelection(bool cut){ if(!hasSelection())return; std::string sel=selection(); app->clipboard=sel;
ag_ext_fire(ag_ext::main,"canvasui_clipboard_write",sel.c_str()); if(cut){pushUndo();deleteSelection();markDirty();} }
inline void TextArea::draw(Canvas2D&ctx){ const Theme&t=app->theme; if(lineStarts.empty())rebuildLines();
Shape2D s; roundRect(s,0.5f,0.5f,w-1,h-1,t.radius*.6f); paintShape(ctx,s,t.field,focused?t.accent:t.fieldBorder,focused?1.5f:1.f);
float size=t.fs(),lh=size*1.5f; size_t selA=std::min(caret,anchor),selB=std::max(caret,anchor);
clipRect.begin(ctx,w,h,t.radius*.6f);
for(size_t li=0;li<lineStarts.size();++li){ float y=5+li*lh-scrollY; if(y+lh<1||y>h-1)continue;
size_t start=lineStarts[li],end=(li+1<lineStarts.size())?lineStarts[li+1]-1:value.size(); std::string line=value.substr(start,end-start);
size_t vs=0; while(vs<line.size()&&textWidth(app,line.substr(0,nextCp(line,vs)),size,false)<scrollX)vs=nextCp(line,vs);
size_t ve=vs; while(ve<line.size()){ size_t n=nextCp(line,ve); if(textWidth(app,line.substr(0,n),size,false)-scrollX>w-16)break; ve=n; }
float vsPx=textWidth(app,line.substr(0,vs),size,false);
if(selA!=selB&&selB>start&&selA<end+1){ size_t aa=(size_t)clampf((float)std::max(selA,start),(float)start,(float)end),bb=(size_t)clampf((float)std::min(selB,end),(float)start,(float)end);
float ax=6+textWidth(app,value.substr(start,aa-start),size,false)-scrollX,bx=6+textWidth(app,value.substr(start,bb-start),size,false)-scrollX;
if(selB>=end&&li+1<lineStarts.size())bx+=size*.5f; ax=clampf(ax,1.f,w-1); bx=clampf(bx,1.f,w-1);
if(bx>ax){ Shape2D r; r.mt(ax,y).lt(bx,y).lt(bx,y+lh).lt(ax,y+lh).close(); paintShape(ctx,r,t.accentSoft,0); } }
drawText(ctx,app,line.substr(vs,ve-vs),6+vsPx-scrollX,y+size*1.05f,size,t.text);
if(focused&&app->caretPhase==0&&caret>=start&&caret<=end){ float cx=clampf(6+textWidth(app,value.substr(start,caret-start),size,false)-scrollX,1.f,w-1);
Shape2D c; c.mt(cx,y+1).lt(cx,y+lh-1); paintShape(ctx,c,0,t.accent,1.5f); } }
clipRect.end(ctx);
float ch=contentH(); if(ch>h){ float trackH=h-8,thumbH=std::max(20.f,trackH*h/ch),ty=4+(trackH-thumbH)*(scrollY/(ch-h));
Shape2D tr; roundRect(tr,w-7,4,4,trackH,2); paintShape(ctx,tr,withA(t.border,90),0);
Shape2D th; roundRect(th,w-7,ty,4,thumbH,2); paintShape(ctx,th,withA(t.accent,180),0); } }
inline void TextArea::onEvent(Event&e){ bool ctrl=(e.modifiers&(MOD_CTRL|MOD_META))!=0; float size=app->theme.fs(),lh=size*1.5f; if(lineStarts.empty())rebuildLines();
switch(e.type){
case EV_POINTER_DOWN:{ float fy=e.localY-5+scrollY; size_t line=(fy<0)?0:(size_t)(fy/lh); float fx=e.localX-6+scrollX;
size_t start=(line<lineStarts.size())?lineStarts[line]:value.size(),end=(line+1<lineStarts.size())?lineStarts[line+1]-1:value.size(),i=start; float prev=0;
while(i<end){ size_t n=nextCp(value,i); float wpx=textWidth(app,value.substr(start,n-start),size,false); if(wpx>fx){i=(fx-prev<wpx-fx)?i:n;break;} prev=wpx;i=n; }
caret=i; if(!(e.modifiers&MOD_SHIFT))anchor=caret; markDirty();
if(e.pointerType==1){ tdrag=true; tscrollActive=false; tdragY=e.localY; tdragScroll=scrollY; } break; }
case EV_POINTER_MOVE:
if(e.pointerType==1&&tdrag){ float dy=e.localY-tdragY;
if(!tscrollActive){ if(std::fabs(dy)<6.f)break; if(contentH()<=h+0.5f){tdrag=false;break;} tscrollActive=true; }
scrollY=clampf(tdragScroll-dy,0.f,std::max(0.f,contentH()-h)); markDirty(); e.stopPropagation(); e.preventDefault(); break; }
if(pressed){Event d=e;d.type=EV_POINTER_DOWN;d.modifiers|=MOD_SHIFT;onEvent(d);} break;
case EV_POINTER_UP: tdrag=false; tscrollActive=false; break;
case EV_WHEEL: scrollY=clampf(scrollY+e.dy,0.f,std::max(0.f,contentH()-h)); markDirty(); e.preventDefault(); app->dispatch(EV_SCROLL,self(),[](Event&){}); break;
case EV_CHAR: if(!ctrl&&e.codePoint>=32){std::string s;encodeCp(e.codePoint,s);insertText(s);e.preventDefault();} break;
case EV_PASTE: insertText(app->clipboard); break;
case EV_KEY_DOWN:{ uint32_t k=e.keyCode; size_t line,col; lineCol(caret,line,col);
if(ctrl&&k==K_A){selectAll();e.preventDefault();}
else if(ctrl&&k==K_C){copySelection(false);e.preventDefault();}
else if(ctrl&&k==K_X){copySelection(true);e.preventDefault();}
else if(ctrl&&k==K_Z){doUndo();e.preventDefault();}
else if(k==K_ENTER){insertText("\n");e.preventDefault();}
else if(k==K_LEFT){if(caret>0)caret=prevCp(value,caret);if(!(e.modifiers&MOD_SHIFT))anchor=caret;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_RIGHT){if(caret<value.size())caret=nextCp(value,caret);if(!(e.modifiers&MOD_SHIFT))anchor=caret;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_UP){caret=indexFromLineCol(line>0?line-1:0,col);if(!(e.modifiers&MOD_SHIFT))anchor=caret;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_DOWN){caret=indexFromLineCol(line+1,col);if(!(e.modifiers&MOD_SHIFT))anchor=caret;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_HOME){caret=lineStarts[line];if(!(e.modifiers&MOD_SHIFT))anchor=caret;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_END){caret=indexFromLineCol(line,100000);if(!(e.modifiers&MOD_SHIFT))anchor=caret;ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_BACKSPACE){pushUndo();if(hasSelection())deleteSelection();else if(caret>0){size_t p=prevCp(value,caret);value.erase(p,caret-p);caret=anchor=p;rebuildLines();}ensureCaretVisible();markDirty();e.preventDefault();}
else if(k==K_DELETE){pushUndo();if(hasSelection())deleteSelection();else if(caret<value.size()){value.erase(caret,nextCp(value,caret)-caret);rebuildLines();}anchor=caret;markDirty();e.preventDefault();}
break; } } }
inline void CheckBox::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=26+textWidth(app,text,app->theme.fs(),false); oh=22; }
inline void CheckBox::toggle(){ checked=!checked; app->sound("toggle"); markDirty(); app->dispatch(EV_TOGGLE,self(),[&](Event&e){e.value=checked?1:0;}); if(onToggle)onToggle(checked); }
inline void CheckBox::draw(Canvas2D&ctx){ const Theme&t=app->theme; float bs=18,by=(h-bs)*.5f; Shape2D s; roundRect(s,0.5f,by+0.5f,bs-1,bs-1,4);
uint32_t bg=checked?t.accent:t.field,bd=checked?t.accent:mixc(t.fieldBorder,t.accent,hoverT); if(!enabled){bg=withA(bg,80);bd=withA(bd,80);}
paintShape(ctx,s,bg,bd,1.5f);
if(checked){ Shape2D c; c.mt(4,by+9).lt(7.5f,by+12.5f).lt(14,by+5.5f); c.set_line_cap(Shape2D::CAP_ROUND).set_line_join(Shape2D::JOIN_ROUND); paintShape(ctx,c,0,t.accentText,2.2f); }
if(focused){ Shape2D f; roundRect(f,-2.5f,by-2.5f,bs+5,bs+5,6); paintShape(ctx,f,0,withA(t.accent,130),1.5f); }
drawText(ctx,app,elideText(app,text,t.fs(),false,w-26),26,h*.5f+t.fs()*.36f,t.fs(),enabled?t.text:t.textDim); }
inline void CheckBox::onEvent(Event&e){ if(e.type==EV_CLICK||(e.type==EV_KEY_DOWN&&e.keyCode==K_SPACE)){toggle();e.preventDefault();} }
inline void RadioButton::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=24+textWidth(app,text,app->theme.fs(),false); oh=20; }
inline void RadioButton::draw(Canvas2D&ctx){
const Theme&t=app->theme; float r=8,cy=h*.5f;
Shape2D s; s.mt(r+r,cy).at(r,cy,r,0,6.2832f,false).close();
paintShape(ctx,s,t.field,selected?t.accent:mixc(t.fieldBorder,t.accent,hoverT),1.5f);
if(selected){ Shape2D d; d.mt(r+4,cy).at(r,cy,4,0,6.2832f,false).close(); paintShape(ctx,d,t.accent,t.accent,0.f); }
if(focused){ Shape2D f; f.mt(r+r+3,cy).at(r,cy,r+3,0,6.2832f,false).close(); paintShape(ctx,f,0,withA(t.accent,130),1.5f); }
drawText(ctx,app,elideText(app,text,t.fs(),false,w-24),24,cy+t.fs()*.36f,t.fs(),t.text);
}
inline void RadioButton::onEvent(Event&e){ if(e.type==EV_CLICK||(e.type==EV_KEY_DOWN&&(e.keyCode==K_SPACE||e.keyCode==K_ENTER))){ if(auto g=group.lock())g->select(value,true); e.preventDefault(); } }
inline RadioButton*RadioGroup::addRadio(const std::string&label,int value){
auto r=std::make_shared<RadioButton>(label); r->value=value;
r->group=std::static_pointer_cast<RadioGroup>(weak_from_this().lock());
r->selected=(value==selected); add(r); return r.get(); }
inline void RadioGroup::select(int value,bool notify){
if(selected==value&&notify)return;
selected=value;
for(auto&c:children){
if(c->isType(T_RADIO)){
RadioButton*rb=(RadioButton*)c.get();
bool sel=(rb->value==value);
if(rb->selected!=sel){ rb->selected=sel; rb->markDirty(); }
}
}
if(notify){ app->sound("toggle"); app->dispatch(EV_CHANGE,self(),[&](Event&e){e.value=(float)value;}); if(onChange)onChange(value); }
}
inline void Slider::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=150; oh=24; }
inline void Slider::setValue(float v,bool commit,bool notify){ v=clampf(std::round(v/step)*step,minV,maxV);
if(v!=value){value=v;markDirty();if(notify&&onInput)onInput(value);}
if(commit){app->sound("tick");if(onChange)onChange(value);app->dispatch(EV_CHANGE,self(),[&](Event&e){e.value=value;});} }
inline void Slider::setFromX(float lx,bool commit){ float t=clampf((lx-8)/std::max(1.f,w-16),0.f,1.f); setValue(minV+t*(maxV-minV),commit); }
inline void Slider::draw(Canvas2D&ctx){ const Theme&t=app->theme; float cy=h*.5f,tx=8,tw=std::max(1.f,w-16),frac=(value-minV)/std::max(0.0001f,maxV-minV);
Shape2D tr; roundRect(tr,tx,cy-2,tw,4,2); paintShape(ctx,tr,t.fieldBorder,0);
if(frac>0.001f){ Shape2D fl; roundRect(fl,tx,cy-2,tw*frac,4,2); paintShape(ctx,fl,t.accent,0); }
float kx=tx+tw*frac,kr=7+hoverT*1.5f+(dragging?1.f:0.f);
Shape2D k; k.mt(kx+kr,cy).at(kx,cy,kr,0,6.2832f,false).close();
paintShape(ctx,k,t.dark?mixc(t.accent,rgba(255,255,255),.25f):t.accent,focused?t.text:t.border,1.5f); }
inline void Slider::onEvent(Event&e){ switch(e.type){ case EV_POINTER_DOWN:dragging=true;setFromX(e.localX,false);markDirty();break;
case EV_POINTER_MOVE:if(dragging)setFromX(e.localX,false);break;
case EV_POINTER_UP:if(dragging){dragging=false;setValue(value,true);markDirty();}break;
case EV_KEY_DOWN: if(e.keyCode==K_LEFT||e.keyCode==K_DOWN){setValue(value-step,true);e.preventDefault();}
else if(e.keyCode==K_RIGHT||e.keyCode==K_UP){setValue(value+step,true);e.preventDefault();}
else if(e.keyCode==K_HOME){setValue(minV,true);e.preventDefault();} else if(e.keyCode==K_END){setValue(maxV,true);e.preventDefault();} break; } }
inline void Toggle::measure(float aw,float ah,float&ow,float&oh){ (void)aw;(void)ah; ow=46+(text.empty()?0:8+textWidth(app,text,app->theme.fs(),false)); oh=22; }
inline void Toggle::update(float dt){ Component::update(dt); float target=checked?1.f:0.f,d=target-knobT;
if(std::fabs(d)>0.001f){knobT+=clampf(d,-dt*12.f,dt*12.f);markDirty();}else knobT=target; }
inline void Toggle::toggle(){ checked=!checked; app->sound("toggle"); markDirty(); app->dispatch(EV_TOGGLE,self(),[&](Event&e){e.value=checked?1:0;}); if(onToggle)onToggle(checked); }
inline void Toggle::draw(Canvas2D&ctx){ const Theme&t=app->theme; float pw2=40,ph2=20,py=(h-ph2)*.5f; Shape2D s; roundRect(s,0.5f,py+0.5f,pw2-1,ph2-1,ph2*.5f);
paintShape(ctx,s,mixc(t.fieldBorder,t.accent,knobT),0);
float kx=knobT*(pw2-ph2)+ph2*.5f;
Shape2D k; k.mt(kx+ph2*.5f-3,py+ph2*.5f).at(kx,py+ph2*.5f,ph2*.5f-3,0,6.2832f,false).close();
paintShape(ctx,k,knobT>0.5f?t.accentText:t.textDim,0);
if(focused){ Shape2D f; roundRect(f,-2.5f,py-2.5f,pw2+5,ph2+5,ph2*.5f+2); paintShape(ctx,f,0,withA(t.accent,130),1.5f); }
if(!text.empty())drawText(ctx,app,elideText(app,text,t.fs(),false,w-48),48,h*.5f+t.fs()*.36f,t.fs(),t.text); }
inline void Toggle::onEvent(Event&e){ if(e.type==EV_CLICK||(e.type==EV_KEY_DOWN&&e.keyCode==K_SPACE)){toggle();e.preventDefault();} }
inline void ProgressBar::draw(Canvas2D&ctx){ const Theme&t=app->theme; Shape2D tr; roundRect(tr,0,0,w,h,h*.5f); paintShape(ctx,tr,t.fieldBorder,0);
float fw=w*clampf(value,0.f,1.f); if(fw>h){ Shape2D fl; roundRect(fl,0,0,fw,h,h*.5f); paintShape(ctx,fl,t.accent,0); } }
inline void ImageComp::setPixels(int wpx,int hpx){ pixels=std::make_unique<uint32_t[]>((size_t)wpx*hpx); pw=wpx; ph=hpx; sw=SizeSpec::fixed((float)wpx); sh=SizeSpec::fixed((float)hpx); }
inline void ImageComp::draw(Canvas2D&ctx){ if(!pixels)return; ctx.image_smoothing_enabled(true); ctx.draw_pixels(pixels.get(),pw,ph,0,0,w,h,ImageAlign::xMidYMid,ImageFit::Meet); ctx.image_smoothing_enabled(false);
Shape2D b; roundRect(b,0.5f,0.5f,w-1,h-1,4); paintShape(ctx,b,0,app->theme.border,1.f); }
inline void CanvasPad::arrange(float ax,float ay,float aw,float ah){ bool changed=(w!=aw||h!=ah); Component::arrange(ax,ay,aw,ah); dpr=app->dpr;
int nw=std::max(1,(int)std::ceil(w*dpr)),nh=std::max(1,(int)std::ceil(h*dpr));
if(!buf||bufW!=nw||bufH!=nh){ buf=std::make_unique<Canvas2D>(nw,nh); bufW=nw; bufH=nh; buf->setTransform(dpr,0,0,dpr,0,0); replay(); } else if(changed)replay(); }
inline void CanvasPad::replay(){ if(!buf)return; const Theme&t=app->theme; buf->clear(t.dark?hsl(t.hue,20,8):rgba(252,252,250)); buf->fill_style(rgba(0,0,0,0));
for(auto&s:strokes){ if(s.pts.size()<2){ if(!s.pts.empty())segment(s.pts[0].x,s.pts[0].y,s.pts[0].x+0.01f,s.pts[0].y); continue; }
Shape2D sh; sh.mt(s.pts[0].x,s.pts[0].y); for(size_t i=1;i<s.pts.size();++i)sh.lt(s.pts[i].x,s.pts[i].y);
sh.set_line_width(s.width).set_line_cap(Shape2D::CAP_ROUND).set_line_join(Shape2D::JOIN_ROUND); buf->stroke_style(s.color); buf->path(sh); } markDirty(); }
inline void CanvasPad::segment(float x0,float y0,float x1,float y1){ if(!buf)return; Shape2D sh; sh.mt(x0,y0).lt(x1,y1);
sh.set_line_width(brushSize).set_line_cap(Shape2D::CAP_ROUND).set_line_join(Shape2D::JOIN_ROUND); buf->fill_style(rgba(0,0,0,0)); buf->stroke_style(brushColor); buf->path(sh); markDirty(); }
inline void CanvasPad::undo(){ if(!strokes.empty()){strokes.pop_back();replay();app->sound("pop");} }
inline void CanvasPad::clear(){ strokes.clear(); replay(); app->sound("close"); }
inline void CanvasPad::draw(Canvas2D&ctx){ if(!buf)return; ctx.image_smoothing_enabled(false); ctx.draw_pixels(buf->get_buffer(),bufW,bufH,0,0,w,h);
Shape2D b; roundRect(b,0.5f,0.5f,w-1,h-1,app->theme.radius*.6f); paintShape(ctx,b,0,focused?app->theme.accent:app->theme.fieldBorder,1.f); }
inline void CanvasPad::onEvent(Event&e){ switch(e.type){
case EV_POINTER_DOWN: drawing=true; strokes.push_back({{{e.localX,e.localY}},brushColor,brushSize}); segment(e.localX,e.localY,e.localX+0.01f,e.localY); break;
case EV_POINTER_MOVE: if(drawing&&!strokes.empty()){ auto&s=strokes.back(); PadPoint p=s.pts.back(); s.pts.push_back({e.localX,e.localY}); segment(p.x,p.y,e.localX,e.localY); } break;
case EV_POINTER_UP: drawing=false; break;
case EV_KEY_DOWN: if((e.modifiers&(MOD_CTRL|MOD_META))&&e.keyCode==K_Z){undo();e.preventDefault();} break; } }
inline void LogPanel::initialize(){ if(app)app->logs.push_back(std::static_pointer_cast<LogPanel>(weak_from_this().lock())); }
inline void LogPanel::draw(Canvas2D&ctx){ const Theme&t=app->theme; Shape2D bg; roundRect(bg,0.5f,0.5f,w-1,h-1,t.radius*.6f); paintShape(ctx,bg,t.field,t.fieldBorder,1.f);
float size=t.fs(0.85f),lh=size*1.55f; int maxLines=std::max(1,(int)((h-10)/lh)),n=(int)app->log.size(),start=std::max(0,n-maxLines);
clipRect.begin(ctx,w,h,t.radius*.6f);
for(int i=start;i<n;++i){ const LogEntry&le=app->log[i]; float y=6+(i-start)*lh+size;
uint32_t cc=le.cat==0?t.info:le.cat==1?t.warning:le.cat==2?t.success:t.accent;
drawText(ctx,app,le.type,8,y,size,cc,0,true); float tw=textWidth(app,le.type,size,true);
drawText(ctx,app,elideText(app,le.target,size,false,w-tw-24),14+tw,y,size,t.textDim); }
if(n==0)drawText(ctx,app,"waiting for events...",8,6+size,size,t.textDim);
clipRect.end(ctx); }
inline void TopBarButton::draw(Canvas2D&ctx){ const Theme&t=app->theme;
uint32_t bg=(action==2)?withA(t.danger,(uint8_t)(hoverT*200)):withA(t.accent,(uint8_t)(hoverT*60));
Shape2D s; roundRect(s,0,0,w,h,5); paintShape(ctx,s,bg,0);
uint32_t ic=action==2?mixc(t.textDim,rgba(255,255,255),hoverT):mixc(t.textDim,t.text,hoverT);
float cx=w*.5f,cy=h*.5f; Shape2D g;
if(action==0){g.mt(cx-5,cy+3).lt(cx+5,cy+3);}
else if(action==1){g.mt(cx-4.5f,cy-4).lt(cx+4.5f,cy-4).lt(cx+4.5f,cy+4).lt(cx-4.5f,cy+4).close();}
else if(action==2){g.mt(cx-4.5f,cy-4.5f).lt(cx+4.5f,cy+4.5f);g.mt(cx+4.5f,cy-4.5f).lt(cx-4.5f,cy+4.5f);}
else{g.mt(cx,cy-5).lt(cx,cy+5);g.mt(cx-5,cy).lt(cx+5,cy);}
g.set_line_cap(Shape2D::CAP_ROUND).set_line_join(Shape2D::JOIN_ROUND); paintShape(ctx,g,0,ic,1.6f); }
inline void TopBarButton::onEvent(Event&e){
if(e.type==EV_CLICK){
if(action==3){Button::fire();return;}
auto w=win.lock(); if(!w)w=window();   // default buttons resolve via parent chain
if(w)app->windowAction(w,action);
} else Button::onEvent(e); }
// ---------------------------------------------------------------------------
// Frame (partial redraw with dirty-rect closure) & Window (per-texture cache)
// ---------------------------------------------------------------------------
inline void Frame::arrange(float ax,float ay,float aw,float ah){ Container::arrange(ax,ay,aw,ah); fullRedraw=true; subtreeDirty=true; }
inline void Frame::renderContent(){
if(!app)return;
int nw=std::max(1,(int)std::ceil(w*app->dpr)),nh=std::max(1,(int)std::ceil(h*app->dpr));
if(!buf||bufW!=nw||bufH!=nh){ buf=std::make_unique<Canvas2D>(nw,nh); bufW=nw; bufH=nh; fullRedraw=true; }
buf->setTransform(app->dpr,0,0,app->dpr,0,0);
const auto& order=orderedChildren();
if(fullRedraw||dirtyRect.empty()){
buf->clear(0);
for(auto&c:order)if(c->visible)app->drawTree(*buf,c);
} else {
float x0=clampf(dirtyRect.x0,0.f,w),y0=clampf(dirtyRect.y0,0.f,h);
float x1=clampf(dirtyRect.x1,0.f,w),y1=clampf(dirtyRect.y1,0.f,h);
if(x1>x0&&y1>y0){
Shape2D r; rectShape(r,x0,y0,x1-x0,y1-y0); paintShape(*buf,r,app->theme.surface,0);
std::vector<bool> sel(order.size(),false);
float bx0=x0,by0=y0,bx1=x1,by1=y1; bool grew=true;
while(grew){ grew=false;
for(size_t i=0;i<order.size();++i){ const ComponentPtr&c=order[i];
if(sel[i]||!c->visible)continue;
float cx0=c->x-12.f,cy0=c->y-12.f,cx1=c->x+c->w+12.f,cy1=c->y+c->h+12.f;
if(cx1>bx0&&cx0<bx1&&cy1>by0&&cy0<by1){
sel[i]=true; grew=true;
if(cx0<bx0)bx0=cx0; if(cy0<by0)by0=cy0; if(cx1>bx1)bx1=cx1; if(cy1>by1)by1=cy1;
} } }
for(size_t i=0;i<order.size();++i)if(sel[i])app->drawTree(*buf,order[i]);
}
}
fullRedraw=false; dirtyRect.reset();
}
inline Window::Window(const std::string&t):title(t){ layout=LAYOUT_ABSOLUTE; interactive=false; buildDecorations(); }
inline void Window::buildDecorations(){
topbar=std::make_shared<TopBar>(); topbar->app=app; topbar->padL=10; topbar->padR=6; topbar->gap=6;
frame=std::make_shared<Frame>(); frame->app=app;
auto tl=std::make_shared<Label>(title); tl->bold=true; tl->sizeMult=0.95f; tl->sw=SizeSpec::fill(); topbar->add(tl);
if(minimizable){auto b=std::make_shared<TopBarButton>(0);topbar->add(b);}
if(maximizable){auto b=std::make_shared<TopBarButton>(1);topbar->add(b);}
if(closable){auto b=std::make_shared<TopBarButton>(2);topbar->add(b);} }
inline void Window::arrange(float ax,float ay,float aw,float ah){
float nw=std::max(240.f,aw),nh=std::max(160.f,ah);
bool sizeChanged=(nw!=w||nh!=h),dprChanged=(app->dpr!=lastDpr);
x=ax;y=ay;
if(app){ app->textRectsDirty=true; app->renderDirty=true; }
if(!sizeChanged&&!dprChanged&&!forceLayout&&topbar)return;
w=nw;h=nh;lastDpr=app->dpr;forceLayout=false;
float th=app->theme.titleH;
topbar->arrange(0,0,w,th); frame->arrange(1,th,w-2,h-th-1);
dirty=true; fullRedraw=true; dirtyRect.reset();
}
inline bool Window::hitTestBody(float lx,float ly)const{
// Test if point is within the window's rounded rectangle
return hitTestRoundRect(lx,ly,0,0,w,h,app?app->theme.radius+2:9);
}
inline void Window::render(){ const Theme&t=app->theme; float dpr=app->dpr;
int nw=std::max(1,(int)std::ceil((w+2*M)*dpr)),nh=std::max(1,(int)std::ceil((h+2*M)*dpr));
if(!buf||bufW!=nw||bufH!=nh){ buf=std::make_unique<Canvas2D>(nw,nh); bufW=nw; bufH=nh; fullRedraw=true; }
Canvas2D&c=*buf; c.setTransform(dpr,0,0,dpr,0,0);
c.save(); c.translate((float)M,(float)M);
bool didFull=fullRedraw;
DirtyRect up;
// Define body shape once so we can use it for fill, clip, and stroke
Shape2D body;
roundRect(body,0.5f,0.5f,w-1,h-1,t.radius+2);
body.set_line_width(active?1.5f:1.f);
if(fullRedraw){
c.clear(0);
// Draw background with shadow (no border yet)
c.fill_style(t.surface);
c.stroke_style(rgba(0,0,0,0)); // Transparent stroke - no border
if(t.shadows) c.drop_shadow(0,5,10,rgba(0,0,0,t.dark?150:70));
c.path(body); // Fill only, with shadow
c.clear_shadow();
topbar->subtreeDirty=true;
frame->subtreeDirty=true;
frame->fullRedraw=true;
fullRedraw=false;
}
// Clip the contents to the window's rounded shape
ClipPath* winClip = new ClipPath();
winClip->set_units(ClipPath::Units::UserSpaceOnUse);
winClip->add(body);
c.set_clip(winClip);
if(topbar->subtreeDirty){
Shape2D tb;
roundRectTop(tb,1,1,w-2,t.titleH-1,t.radius+1);
paintShape(c,tb,t.topbar,0);
Shape2D ln;
ln.mt(1,t.titleH).lt(w-1,t.titleH);
paintShape(c,ln,0,t.border,1.f);
app->drawTree(c,topbar);
topbar->subtreeDirty=false;
up.add(0,0,w,t.titleH,2.f);
}
if(frame->subtreeDirty){
if(frame->fullRedraw||frame->dirtyRect.empty()){
Shape2D fr;
rectShape(fr,frame->x,frame->y,frame->w,frame->h);
paintShape(c,fr,t.surface,0);
up.add(frame->x,frame->y,frame->w,frame->h,2.f);
} else {
up.add(frame->x+frame->dirtyRect.x0,frame->y+frame->dirtyRect.y0,
frame->dirtyRect.x1-frame->dirtyRect.x0,frame->dirtyRect.y1-frame->dirtyRect.y0,2.f);
}
frame->renderContent();
if(frame->buf){
c.image_smoothing_enabled(false);
c.draw_pixels(frame->buf->get_buffer(),frame->bufW,frame->bufH,
frame->x,frame->y,frame->w,frame->h);
c.image_smoothing_enabled(true);
}
frame->subtreeDirty=false;
}
// Remove clip before drawing border
c.clear_clip();
delete winClip;
// Draw border on top of everything
c.fill_style(rgba(0,0,0,0)); // Transparent fill
c.stroke_style(active?t.borderActive:t.border);
c.path(body); // Stroke only
c.restore();
if(didFull||up.empty()) up.add(-(float)M,-(float)M,w+2.f*M,h+2.f*M);
float x0=clampf(up.x0+M,0.f,(float)(w+2*M)),y0=clampf(up.y0+M,0.f,(float)(h+2*M));
float x1=clampf(up.x1+M,0.f,(float)(w+2*M)),y1=clampf(up.y1+M,0.f,(float)(h+2*M));
upX=(int)std::floor(x0*dpr); upY=(int)std::floor(y0*dpr);
upW=std::min(bufW-upX,(int)std::ceil(x1*dpr)-upX);
upH=std::min(bufH-upY,(int)std::ceil(y1*dpr)-upY);
if(upW<=0||upH<=0){upX=0;upY=0;upW=bufW;upH=bufH;}
dirtyRect.reset();
++texVer;
dirty=false; }
} // namespace cui
#endif // CANVASUI_COMPONENTS_HPP
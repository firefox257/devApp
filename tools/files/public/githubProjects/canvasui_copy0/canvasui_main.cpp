// /system/cpp/canvasui_main.cpp
#define DEBUG
#include <autogen.hpp>
ag_dedicated_thread_count(1);
ag_undedicated_thread_count(2);
// ---------------------------------------------------------------------------
// Interop allocation (JS-only symbols).
// OWNERSHIP CONTRACT (single owner, no double frees, no leaks):
//   * JS allocates payload buffers with cppmalloc and passes them to
//     runtime.callExport(...). The Autogen core releases pointer arguments
//     after the call completes (observed behavior — manually cppfree-ing
//     them from JS caused the double-free trap).
//   * Therefore: C++ export bodies ONLY COPY the payload; they never free it.
//     JS never calls cppfree on buffers handed to callExport.
//   * cppfree exists only for JS-owned buffers that are NOT export args.
// The old mutex + address-tracking band-aid is gone: object lifetimes are
// handled by shared_ptr/weak_ptr/unique_ptr inside the UI tree, and std::mutex
// is forbidden under Autogen rules anyway.
// ---------------------------------------------------------------------------

#include <graphics/canvas2d.cpp>
#include <canvasui/canvasui.hpp>
registerGlobal(cui::Application, ui);
using namespace cui;
// ---------------------------------------------------------------- helpers
static std::shared_ptr<Label> valueLabel(float v, int dec = 0) {
char buf[32];
if (dec == 0) snprintf(buf, sizeof(buf), "%d", (int)v);
else snprintf(buf, sizeof(buf), "%.*f", dec, v);
auto l = std::make_shared<Label>(buf);
l->role = 2; l->sizeMult = 0.9f; l->sw = SizeSpec::fixed(42); l->align = 2;
return l;
}
static ContainerPtr row(Application* app, float gap = 8) {
auto r = std::make_shared<Container>();
r->app = app; r->layout = LAYOUT_STACK_H; r->gap = gap; r->align = ALIGN_CENTER;
r->sh = SizeSpec::auto_(); r->interactive = false;
return r;
}
static ContainerPtr sliderRow(Application* app, const char* name, float mn, float mx,
float step, float v, std::function<void(float)> apply, int dec = 0) {
auto r = row(app, 6);
auto nm = std::make_shared<Label>(name); nm->sw = SizeSpec::fixed(78); nm->sizeMult = 0.9f;
r->add(nm);
auto s = std::make_shared<Slider>(mn, mx, step, v); s->sw = SizeSpec::fill();
auto val = valueLabel(v, dec);
std::weak_ptr<Label> valW = val;                 // cross-widget refs are WEAK
s->onInput = [valW, apply, dec](float nv) {
auto val = valW.lock(); if (!val) return;
char buf[32];
if (dec == 0) snprintf(buf, sizeof(buf), "%d", (int)nv);
else snprintf(buf, sizeof(buf), "%.*f", dec, nv);
val->text = buf; val->markDirty();
apply(nv);
};
r->add(s); r->add(val);
return r;
}
ag_export(ui_demo)
uint32_t ui_demo() {
if (!ui || !ui->inited) return 0;
Application* app = ui;
Theme& t = app->theme;
float W = (float)app->W, H = app->deskH();
bool narrow = W < 860;
auto place = [&](int i, float wantW, float wantH, float wideX, float wideY,
float& ox, float& oy, float& ow, float& oh) {
if (narrow) {
ow = std::max(240.f, W - 24.f - i * 10.f);
ox = 12.f + i * 10.f;
oy = 8.f + i * 26.f;
oh = std::max(160.f, std::min(wantH, H - oy - 8.f));
} else {
ow = std::min(wantW, W - 24.f);
oh = std::min(wantH, H - 16.f);
ox = wideX; oy = wideY;
}
};
float x, y, w, h;
place(0, 470, 560, 24, 18, x, y, w, h);
WindowPtr w1 = app->createWindow("Components", x, y, w, h);
auto star = std::make_shared<TopBarButton>(3);
star->win = w1;
star->onClick = [app]() { app->theme.hue = (float)(rand() % 360); app->themeChanged(); app->sound("pop"); };
w1->topbar->children.insert(w1->topbar->children.begin() + 2, star);
w1->topbar->invalidateOrder();
star->parent = w1->topbar; star->app = app; star->initialize();
auto sv = std::make_shared<ScrollView>();
sv->gap = t.spacing;
w1->frame->add(sv);
auto head = std::make_shared<Label>("Basic components"); head->bold = true; head->sizeMult = 1.2f;
sv->add(head);
auto btns = row(app);
auto b1 = std::make_shared<Button>("Primary", 1);
auto b2 = std::make_shared<Button>("Secondary", 0);
auto b3 = std::make_shared<Button>("Danger", 2);
auto clickCount = std::make_shared<Label>("clicks: 0"); clickCount->role = 1; clickCount->sizeMult = 0.9f;
std::weak_ptr<Label> ccW = clickCount;
auto countClick = [ccW]() { auto cc = ccW.lock(); if (!cc) return; static int clicks = 0; ++clicks; cc->text = "clicks: " + std::to_string(clicks); cc->markDirty(); };
b1->onClick = countClick; b2->onClick = countClick; b3->onClick = countClick;
btns->add(b1); btns->add(b2); btns->add(b3); btns->add(clickCount);
sv->add(btns);
auto checks = row(app, 16);
auto gridCb = std::make_shared<CheckBox>("Desktop grid", t.grid);
gridCb->onToggle = [app](bool v) { app->theme.grid = v; app->themeChanged(); };
auto shadowTg = std::make_shared<Toggle>("Shadows", t.shadows);
shadowTg->onToggle = [app](bool v) { app->theme.shadows = v; app->themeChanged(); };
checks->add(gridCb); checks->add(shadowTg);
sv->add(checks);
auto input = std::make_shared<TextInput>("Type here - Ctrl+A / C / V / Z");
input->name = "input";
sv->add(input);
auto notesL = std::make_shared<Label>("Notes (multiline, wheel scrolls)");
notesL->role = 1; notesL->sizeMult = 0.85f;
sv->add(notesL);
auto notes = std::make_shared<TextArea>(
"CanvasUI Phase 1\n"
"All rendering: C++ software rasterizer.\n"
"Windows, layouts, events - worker 1.\n"
"Edit me: arrows, Home/End, Enter.\n"
"Line five\nLine six\nLine seven\nLine eight");
notes->name = "notes"; notes->sh = SizeSpec::fixed(96);
sv->add(notes);
auto layoutL = std::make_shared<Label>("Layout mode (live):"); layoutL->role = 1; layoutL->sizeMult = 0.85f;
sv->add(layoutL);
auto rg = std::make_shared<RadioGroup>();
rg->layout = LAYOUT_STACK_H; rg->gap = 12; rg->sh = SizeSpec::auto_();
rg->addRadio("Stack", 0); rg->addRadio("Dock", 1); rg->addRadio("Absolute", 2);
sv->add(rg);
auto layoutDemo = std::make_shared<Container>();
layoutDemo->app = app; layoutDemo->sh = SizeSpec::fixed(64); layoutDemo->gap = 6;
layoutDemo->interactive = false;
auto pa = std::make_shared<Container>(); pa->panel = true; pa->panelColor = t.accentSoft; pa->app = app;
auto pb = std::make_shared<Container>(); pb->panel = true; pb->panelColor = withA(t.info, 46); pb->app = app;
auto pc = std::make_shared<Container>(); pc->panel = true; pc->panelColor = withA(t.success, 46); pc->app = app;
auto la = std::make_shared<Label>("A"); la->align = 1;
auto lb = std::make_shared<Label>("B"); lb->align = 1;
auto lc = std::make_shared<Label>("C"); lc->align = 1;
pa->add(la); pb->add(lb); pc->add(lc);
layoutDemo->add(pa); layoutDemo->add(pb); layoutDemo->add(pc);
std::weak_ptr<Container> ldW = layoutDemo, paW = pa, pbW = pb, pcW = pc;
rg->onChange = [ldW, paW, pbW, pcW](int mode) {
auto layoutDemo = ldW.lock(); auto pa = paW.lock(); auto pb = pbW.lock(); auto pc = pcW.lock();
if (!layoutDemo || !pa || !pb || !pc) return;
if (mode == 0) {
layoutDemo->layout = LAYOUT_STACK_H;
for (auto& p : { pa, pb, pc }) { p->sw = SizeSpec::fill(); p->sh = SizeSpec::fill(); p->dock = 4; }
} else if (mode == 1) {
layoutDemo->layout = LAYOUT_DOCK;
pa->dock = 0; pa->sw = SizeSpec::fixed(64); pa->sh = SizeSpec::fill();
pb->dock = 1; pb->sw = SizeSpec::fixed(64); pb->sh = SizeSpec::fill();
pc->dock = 4; pc->sw = SizeSpec::fill(); pc->sh = SizeSpec::fill();
} else {
layoutDemo->layout = LAYOUT_ABSOLUTE;
pa->x = 0;   pa->y = 0;  pa->sw = SizeSpec::fixed(80); pa->sh = SizeSpec::fixed(28);
pb->x = 92;  pb->y = 18; pb->sw = SizeSpec::fixed(80); pb->sh = SizeSpec::fixed(28);
pc->x = 184; pc->y = 6;  pc->sw = SizeSpec::fixed(80); pc->sh = SizeSpec::fixed(28);
}
layoutDemo->relayout();
};
sv->add(layoutDemo);
auto progRow = row(app, 8);
auto progL = std::make_shared<Label>("Progress"); progL->sw = SizeSpec::fixed(60); progL->sizeMult = 0.9f;
auto progS = std::make_shared<Slider>(0, 100, 1, 62); progS->sw = SizeSpec::fill();
auto prog = std::make_shared<ProgressBar>(); prog->sw = SizeSpec::fixed(70); prog->value = 0.62f;
std::weak_ptr<ProgressBar> progW = prog;
progS->onInput = [progW](float v) { if (auto p = progW.lock()) { p->value = v * 0.01f; p->markDirty(); } };
progRow->add(progL); progRow->add(progS); progRow->add(prog);
sv->add(progRow);
auto imgRow = row(app, 10);
auto img = std::make_shared<ImageComp>();
img->setPixels(48, 48);
app->demoImage = img;
app->regenerateDemoImage();
auto imgL = std::make_shared<Label>("Procedural RGBA (draw_pixels)");
imgL->role = 1; imgL->sizeMult = 0.85f;
imgRow->add(img); imgRow->add(imgL);
sv->add(imgRow);
// ============ 2. Theme Studio ============
place(1, 300, 430, W - 324, 18, x, y, w, h);
WindowPtr w2 = app->createWindow("Theme Studio", x, y, w, h);
auto sv2 = std::make_shared<ScrollView>(); sv2->gap = t.spacing;
w2->frame->add(sv2);
auto th = std::make_shared<Label>("Theme Studio"); th->bold = true; th->sizeMult = 1.2f;
sv2->add(th);
sv2->add(sliderRow(app, "Accent hue", 0, 360, 1, t.hue, [app](float v) { app->theme.hue = v; app->themeChanged(); }));
sv2->add(sliderRow(app, "Radius", 0, 16, 1, t.radius, [app](float v) { app->theme.radius = v; app->themeChanged(); }));
sv2->add(sliderRow(app, "Density", 4, 16, 1, t.spacing, [app](float v) { app->theme.spacing = v; app->themeChanged(); }));
sv2->add(sliderRow(app, "Font scale", 0.85f, 1.3f, 0.05f, t.fontScale, [app](float v) { app->theme.fontScale = v; app->themeChanged(); }, 2));
sv2->add(sliderRow(app, "Opacity", 0.6f, 1.f, 0.05f, t.winOpacity, [app](float v) { app->theme.winOpacity = v; app->renderDirty = true; }, 2));
auto darkTg = std::make_shared<Toggle>("Dark mode", t.dark);
darkTg->onToggle = [app](bool v) { app->theme.dark = v; app->themeChanged(); };
sv2->add(darkTg);
auto act1 = row(app);
auto reset = std::make_shared<Button>("Reset", 0);
auto random = std::make_shared<Button>("Randomize", 1);
std::weak_ptr<Toggle> darkW = darkTg;
reset->onClick = [app, darkW]() {
Theme& tt = app->theme;
tt.hue = 197; tt.radius = 9; tt.spacing = 10; tt.fontScale = 1; tt.winOpacity = 1; tt.dark = true;
if (auto dg = darkW.lock()) { dg->checked = true; dg->knobT = 1; dg->markDirty(); }
app->themeChanged(); app->sound("toggle");
};
random->onClick = [app]() {
Theme& tt = app->theme;
tt.hue = (float)(rand() % 360);
tt.radius = (float)(rand() % 15);
tt.spacing = 4.f + (float)(rand() % 11);
app->themeChanged(); app->sound("pop");
};
act1->add(reset); act1->add(random);
sv2->add(act1);
auto act2 = row(app);
auto spawn = std::make_shared<Button>("New window", 0);
spawn->onClick = [app]() { app->spawnScratch(); };
auto exportBtn = std::make_shared<Button>("Export PNG", 1);
exportBtn->onClick = []() { ag_ext_fire(ag_ext::main, "canvasui_export"); };
act2->add(spawn); act2->add(exportBtn);
sv2->add(act2);
// ============ 3. Sketchpad ============
place(2, 400, 320, 24, H - 336, x, y, w, h);
WindowPtr w3 = app->createWindow("Sketchpad", x, y, w, h);
auto f3 = w3->frame;
auto pad = std::make_shared<CanvasPad>();
pad->name = "sketchpad"; pad->brushColor = t.accent; pad->brushSize = 4;
f3->add(pad);
auto tools = row(app, 5);
uint32_t palette[6] = { t.accent, t.danger, t.warning, t.success, t.info, t.text };
std::weak_ptr<CanvasPad> padW = pad;
// Shared vector of WEAK swatch refs: fully populated BEFORE any lambda is
// created (the old code captured a partially-filled raw array — UB).
auto swW = std::make_shared<std::vector<std::weak_ptr<Swatch>>>();
for (int i = 0; i < 6; ++i) {
auto sw = std::make_shared<Swatch>();
sw->color = palette[i]; sw->selected = (i == 0);
sw->sw = SizeSpec::fixed(20); sw->sh = SizeSpec::fixed(20);
swW->push_back(sw);
tools->add(sw);
}
for (int i = 0; i < 6; ++i) {
auto sw = (*swW)[i].lock();
sw->onPick = [padW, i, swW]() {
auto pad = padW.lock(); auto sel = (*swW)[i].lock();
if (!pad || !sel) return;
pad->brushColor = sel->color;
for (int k = 0; k < 6; ++k) if (auto s = (*swW)[k].lock()) { s->selected = (k == i); s->markDirty(); }
};
}
auto brush = std::make_shared<Slider>(1, 24, 1, 4); brush->sw = SizeSpec::fill();
brush->onInput = [padW](float v) { if (auto p = padW.lock()) p->brushSize = v; };
tools->add(brush);
auto undoB = std::make_shared<Button>("Undo", 0); undoB->onClick = [padW]() { if (auto p = padW.lock()) p->undo(); };
auto clearB = std::make_shared<Button>("Clear", 2); clearB->onClick = [padW]() { if (auto p = padW.lock()) p->clear(); };
tools->add(undoB); tools->add(clearB);
f3->add(tools);
// ============ 4. Event Monitor ============
place(3, 340, 280, W - 364, H - 296, x, y, w, h);
WindowPtr w4 = app->createWindow("Event Monitor", x, y, w, h);
auto f4 = w4->frame;
auto mh = std::make_shared<Label>("Routed events (capture + bubble)");
mh->bold = true; mh->sizeMult = 0.92f;
f4->add(mh);
auto lp = std::make_shared<LogPanel>();
f4->add(lp);
app->markAllDirty();
return 1;
}
ag_export(ui_init)
uint32_t ui_init(uint32_t w, uint32_t h, float dpr) {
if (!ui) ui = new Application();
ui->init((int)w, (int)h, dpr);
if (ui->inited && ui->windows.empty()) ui_demo();
return 1;
}
ag_export(ui_resize)
uint32_t ui_resize(uint32_t w, uint32_t h, float dpr) {
if (!ui) return 0;
ui->resize((int)w, (int)h, dpr);
return 1;
}
ag_export(ui_tick)
uint32_t ui_tick(uint32_t timeMs) {
return ui ? ui->tick(timeMs) : 0;
}
// Payload ownership: copy only. The Autogen core frees `ptr` after the call.
ag_export(ui_push_event)
uint32_t ui_push_event(uint32_t ptr) {
if (!ui || !ptr) return 0;
InputEvent ev;
memcpy(&ev, (const void*)(uintptr_t)ptr, sizeof(InputEvent));
ui->pushRaw(ev);
return 1;
}
ag_export(ui_push_text)
uint32_t ui_push_text(uint32_t type, uint32_t ptr, uint32_t len) {
if (!ui || !ptr) return 0;
std::string text((const char*)(uintptr_t)ptr, len);
if (type == RAW_PASTE) ui->pasteText(text);
return 1;
}
ag_export(ui_load_font)
uint32_t ui_load_font(uint32_t ptr, uint32_t len) {
if (!ui || !ptr || !len) return 0;
ui->loadFont((const unsigned char*)(uintptr_t)ptr, len);   // Font copies the bytes
return ui->font ? 1 : 0;
}
ag_export(ui_repaint)
uint32_t ui_repaint() {
if (!ui) return 0;
ui->repaint();
return 1;
}
ag_export(ui_snapshot)
uint32_t ui_snapshot() {
if (!ui) return 0;
ui->composeSnapshot();
return ui->front ? (uint32_t)(uintptr_t)ui->front->get_buffer() : 0;
}
ag_export(ui_get_frame_buffer)
uint32_t ui_get_frame_buffer() { return (ui && ui->front) ? (uint32_t)(uintptr_t)ui->front->get_buffer() : 0; }
ag_export(ui_get_frame_width)
uint32_t ui_get_frame_width()  { return ui ? (uint32_t)ui->pw : 0; }
ag_export(ui_get_frame_height)
uint32_t ui_get_frame_height() { return ui ? (uint32_t)ui->ph : 0; }
ag_export(ui_get_frame_seq)
uint32_t ui_get_frame_seq()    { return ui ? ui->seq : 0; }
ag_export(ui_spawn_window)
uint32_t ui_spawn_window() {
if (ui) ui->spawnScratch();
return 1;
}
ag_export(ui_shutdown)
uint32_t ui_shutdown() {
if (ui) {
ui->shutdown();
delete ui;
ui = nullptr;
}
return 1;
}
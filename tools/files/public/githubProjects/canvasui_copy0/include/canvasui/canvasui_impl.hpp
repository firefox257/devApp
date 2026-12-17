// ./include/canvasui/canvasui_impl.hpp
// ---------------------------------------------------------------------------
// Umbrella implementation header.
//
// The smart-pointer refactor split the definitions into two files:
//   canvasui_components.hpp  -> text helpers, Component/Container, ScrollView,
//                               all widgets, Frame, Window
//   canvasui_application.hpp -> markContainerAll + all Application::* methods
//
// This header forwards to them so legacy include paths keep resolving:
//   canvasui.hpp -> canvasui_core.hpp + canvasui_impl.hpp
//   canvasui_impl.hpp -> canvasui_application.hpp
//                          -> canvasui_components.hpp
//                               -> canvasui_core.hpp
//
// Single definition site per method — including any combination of these
// headers is safe (include guards + one inline definition each).
// ---------------------------------------------------------------------------
#ifndef CANVASUI_IMPL_HPP
#define CANVASUI_IMPL_HPP
#include "canvasui_application.hpp"
#endif // CANVASUI_IMPL_HPP
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "ui/dialog_window.h"
#include "ui/window.h"

// «Acerca de»: versión, desarrollador, licencia y enlaces al proyecto.
std::unique_ptr<cutefish::ui::DialogWindow> crearAcerca(cutefish::ui::Window* ventana,
                                                        std::function<void(const std::string& url)> alAbrirWeb);

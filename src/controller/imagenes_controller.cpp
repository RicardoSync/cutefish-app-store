#include "controller/imagenes_controller.h"

using namespace cutefish;

ImagenesController::ImagenesController(ImagenDao& dao)
    : m_dao(dao)
{
    m_hilos.post([this] { m_dao.limpiar(); });
}

componentes::PedirImagen ImagenesController::pedir()
{
    return [this](const std::string& url, std::function<void(const std::string&)> alLlegar) {
        if (const std::string archivo = m_dao.enCache(url); !archivo.empty()) {
            alLlegar(archivo);
            return base::Job();
        }
        return m_hilos.run([this, url] { return m_dao.traer(url); },
                           [alLlegar](std::string archivo) {
                               if (!archivo.empty())
                                   alLlegar(archivo);
                           });
    };
}

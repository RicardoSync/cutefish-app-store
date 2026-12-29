#pragma once

#include "base/thread_pool.h"
#include "dao/imagen_dao.h"
#include "view/componentes.h"

// Descarga iconos y capturas en sus propios hilos.
class ImagenesController
{
public:
    explicit ImagenesController(ImagenDao& dao);
    componentes::PedirImagen pedir();

private:
    ImagenDao& m_dao;
    // Aparte del resto, para que muchas imágenes no retrasen una búsqueda.
    cutefish::base::ThreadPool m_hilos {6};
};

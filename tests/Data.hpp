typedef signed short MY_TYPE;
#ifndef __DATA__
#define __DATA__
#include "RtAudio.h"
#include <iostream>
#include <numeric>
#include <cstdlib>
#include <cstring>
#ifndef FORMAT
#define FORMAT RTAUDIO_SINT16
#endif //FORMAT
#ifndef N_CHANNELS
#define N_CHANNELS 1
#endif // N_CHANNELS
#endif
class Data
{
    private:
        // Taille d'échantillons par buffer ( = L)
        size_t buffer_size;
        // Nombre de bytes dans le buffer
        unsigned int buffer_bytes;
        // Tableau impulsion
        MY_TYPE* impulsion;
        // Nombre d'échantillon dans l'impulsion ( = M)
        size_t impulsion_size;
        // Tableau de queue 
        MY_TYPE* queue;
        // Nombre d'échantillon dans la queue ( = M - 1)
        size_t queue_size;
    public:
        Data(size_t buffer_size, MY_TYPE* impulsion, size_t impulsion_size);
        ~Data() { delete [] queue;}
        int convolution_temps(MY_TYPE* buffer_entree, MY_TYPE* convolution);
        int convolution_frequence(MY_TYPE* buffer_entree, MY_TYPE* convolution);
        int gestion_queue(MY_TYPE* convolution, MY_TYPE* buffer_sortie);
};
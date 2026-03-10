/******************************************/
/*
  duplex.cpp
  by Mathias Réus 2019-2020 duplex.cpp

  Ce programme implémente un effet de reverbération
*/
/******************************************/

#include "RtAudio.h"
#include <iostream>
#include <numeric>
#include <cstdlib>
#include <cstring>
#include <sys/time.h>
#include <sys/resource.h>
#include <math.h>
#include "somefunc.cpp"
typedef double MY_TYPE;
#define FORMAT          RTAUDIO_FLOAT64
#define N_CHANNELS      1
#define FS              44100
#define N_PROCESS_TIME  100

void set_array_zero(MY_TYPE* arr, size_t size)
{
   for(int i = 0; i < (int) size ; i++){arr[i] = 0;}
}


typedef struct {
  // BUFFER
  unsigned int    buffer_size;
  // IMPULSION 
  unsigned int    impulsion_size;
  MY_TYPE*        impulsion;
  // CONVOLUTION ET QUEUE
  MY_TYPE*        convolution;
  MY_TYPE*        queue;
  // FFT
  bool            est_frequence;
  unsigned int    fft_size;
  MY_TYPE*        buffer_fft_r;
  MY_TYPE*        buffer_fft_i;
  MY_TYPE*        impulsion_fft_r;
  MY_TYPE*        impulsion_fft_i;
  // TIMER
  int             compteur_time;
  double          temps_reel_limite;
  double          process_time_tab[N_PROCESS_TIME]; 
  double          process_time_pourcentage;
  double          process_time_moy;     
} Data;

void convolution_temps(MY_TYPE* buffer_entree, Data* p_data)
/*
    Fais la convolution en temps entre le buffer d'entrée et le buffer de sortie.

    Params : 
      [in]     (MYTYPE *)  buffer_entree  : Le buffer qui va se faire convoluer
      [in-out] (Data*)     p_data         : Pointeur vers la structure des données
*/
{
    unsigned int convolution_size = p_data->buffer_size + p_data->impulsion_size - 1;
    // Opération de convolution
    for(int i = 0; i < (int) convolution_size; i ++ )
    {
        // Déterminition du nombre de terme à sommer / multiplier
        int kmin = (i >= (int) p_data->impulsion_size ? (int) i - p_data->impulsion_size + 1 : 1 );
        int kmax = (i < (int) p_data->buffer_size ? i : (int) p_data->buffer_size );
        // Convolution 
        MY_TYPE temp = 0;
        for(int k = kmin ; k < kmax; k++)
        {
            temp = temp + buffer_entree[k] * p_data->impulsion[i - k];
        }
        p_data->convolution[i] = temp;
    }
}

void convolution_frequence(MY_TYPE* buffer_entree, Data* p_data)
/*
    Fais la convolution en fréquence entre le buffer d'entrée et le buffer de sortie.

    Params : 
      [in]     (MYTYPE *)  buffer_entree     : Le buffer qui va se faire convoluer
      [in-out] (Data*)     p_data            : Pointeur vers la structure des données
*/
{
   // Calcul de fft du buffer
   memcpy(p_data->buffer_fft_r, buffer_entree, p_data->buffer_size * sizeof(MY_TYPE));
   fftr(p_data->buffer_fft_r, p_data->buffer_fft_i, p_data->fft_size);

   // Multiplication complexe terme à terme
   for(int i = 0; i < (int) p_data->fft_size; i++)
   { 
      p_data->buffer_fft_r[i] =  p_data->buffer_fft_r[i] * p_data->impulsion_fft_r[i] - 
                                 p_data->buffer_fft_i[i] * p_data->impulsion_fft_i[i];
      p_data->buffer_fft_i[i] =  p_data->buffer_fft_r[i] * p_data->impulsion_fft_i[i] +
                                 p_data->buffer_fft_i[i] * p_data->impulsion_fft_r[i];
   }

   // Retour dans le domaine temporel
   ifft(p_data->buffer_fft_r, p_data->buffer_fft_i, p_data->fft_size);
   unsigned int convolution_size = p_data->buffer_size + p_data->impulsion_size - 1;
   memcpy(p_data->convolution, p_data->buffer_fft_r, convolution_size * sizeof(MY_TYPE));

   // On reset les fft des buffers 
   for(int i = 0; i < (int) p_data->fft_size ; i++){p_data->buffer_fft_r[i] = 0;}
   for(int i = 0; i < (int) p_data->fft_size ; i++){p_data->buffer_fft_i[i] = 0;}
}


void gestion_queue(Data* p_data, MY_TYPE* buffer_sortie)
/*
    On gère la queue en faisant les choses suivantes choses : 
        1) Overlapp add: On additionne les M - 1 coefficients dans la queue à notre convolution (les M - 1 dernier coeff
        de la convolution de la convolution du buffer précédent)
        2) On enregistre dans le buffer de sortie la somme précédente
        3) On place les M - 1 coefficients de la convolution dans la queue
    
    Params : 
      [in-out] (Data*)     p_data            : Pointeur vers la structure des données
      [out]    (MYTYPE *)  buffer_sortie     : Le buffer de sortie reverb 
*/
{
    // Étape 1 : Overlapp add
    for(int i = 0; i < (int) p_data->impulsion_size - 1; i++)
    {
        p_data->convolution[i] += p_data->queue[i];
    }
    // Étape 2 : On enregistre vers le buffer de sortie
    unsigned int buffer_bytes = p_data->buffer_size * N_CHANNELS * sizeof(MY_TYPE);
    memcpy(buffer_sortie, p_data->convolution, buffer_bytes);
    // Étape 3 : On enregistre la nouvelle queue
    unsigned int queue_bytes = (p_data->impulsion_size  - 1) * sizeof( MY_TYPE );
    memcpy(p_data->queue, (p_data->convolution+p_data->buffer_size), queue_bytes);
}

void gestion_process_time(double process_time_start, Data* p_data)
/*
   Gestion de la mesure des performances. Tout les N_PROCESS_TIME buffer on fait une moyenne 
   et on donne la proportion en % des valeurs non traités en temps réel. 

   Params:
      [in]     (double)       process_time_start   : Temps de départ
      [in-out] (Data*)        p_data               : Pointeur vers la structure des données
*/
{
   p_data->compteur_time++;
   if (p_data->compteur_time == N_PROCESS_TIME)
   { // On a traité 100 buffers

      // Mis à zéro du compteur, moyenne et proportion
      p_data->compteur_time = 0;
      p_data->process_time_moy = 0;
      p_data->process_time_pourcentage = 0;

      // Calcul moyenne et proportion
      for(int i = 0; i < N_PROCESS_TIME; i++)
      {
         p_data->process_time_moy           += p_data->process_time_tab[i];
         if ( p_data->process_time_tab[i] >= p_data->temps_reel_limite ) {p_data->process_time_pourcentage++;}
      }
      p_data->process_time_moy         /= N_PROCESS_TIME;
      p_data->process_time_pourcentage *= 100 / N_PROCESS_TIME;

      // Affichage des mesures
      std::cout << "\nMesure de performance sur une moyenne de "                    << N_PROCESS_TIME                   << 
         " buffers"  << std::endl;
      std::cout << "Temps limite de traitement temps réel : "                       << p_data->temps_reel_limite        <<
         " ms"       << std::endl;
      std::cout << "Moyenne de temps de traitement : "                              << p_data->process_time_moy         << 
         " ms"       << std::endl;
      std::cout << "Pourcentage de buffer avec un temps de traitement trop long "   << p_data->process_time_pourcentage <<
         " %"        << std::endl;
   }
   p_data->process_time_tab[p_data->compteur_time] = get_process_time() - process_time_start;
}

void usage( void ) {
  // Error function in case of incorrect command-line
  // argument specifications
  std::cout << "\nuseage: duplex N fs buffer_size impulsion_size est_frequence\n";
  std::cout << "    buffer_size = nombre de frame par buffer,\n";
  std::cout << "    impulsion_size = nombre de frame dans la réponse impulsionnelle,\n";
  std::cout << "    est_frequence = utilisation de frequence (1) ou non (0)\n";
  exit( 0 );
}

int inout( void *outputBuffer, void *inputBuffer, unsigned int /*nBufferFrames*/,
           double /*streamTime*/, RtAudioStreamStatus status, void *data )
{


   
   // Overflow / Underflow
   if ( status ) std::cout << "Stream over/underflow detected." << std::endl;

   // Process time start
   double process_time_start = get_process_time(); 
   
   // Importation des données
   Data* p_data            = (Data*)      data;
   MY_TYPE* input_buffer   = (MY_TYPE*)   inputBuffer;
   MY_TYPE* output_buffer  = (MY_TYPE*)   outputBuffer;

   // Convolution
   void (*convoluer)(MY_TYPE*, Data*) = (p_data->est_frequence ? &convolution_frequence : &convolution_temps);
   convoluer(input_buffer, p_data);

   // Gestion de queue
   gestion_queue(p_data, output_buffer);

   // Process time stop
   gestion_process_time(process_time_start, p_data);

   return 0;
}

int main( int argc, char *argv[] )
{

   unsigned int    iDevice        = 0; 
   unsigned int    oDevice        = 0;
   unsigned int    iOffset        = 0;
   unsigned int    oOffset        = 0;
   unsigned int    channels       = N_CHANNELS;
   unsigned int    fs             = FS;

  // Minimal command-line checking
  if (argc != 4 ) usage();

  RtAudio adac;
  if ( adac.getDeviceCount() < 1 ) {
    std::cout << "\nNo audio devices found!\n";
    exit( 1 );
  }
   // Récupération des valeurs en option 
   unsigned int    buffer_size    = (unsigned int)  atoi(argv[1]);
   unsigned int    impulsion_size = (unsigned int)  atoi(argv[2]);
   bool            est_frequence  = (bool)          atoi(argv[3]);

   // Set the same number of channels for both input and output.
   RtAudio::StreamParameters iParams, oParams;
   iParams.deviceId = iDevice;
   iParams.nChannels = channels;
   iParams.firstChannel = iOffset;
   oParams.deviceId = oDevice;
   oParams.nChannels = channels;
   oParams.firstChannel = oOffset;

   // Importation impulsion
   FILE* file_impulsion = fopen("./impres", "rb");
   if (file_impulsion == NULL) 
   {printf("ATTENTION : Importation impossible de la réponse impulsionnelle\n");}
   MY_TYPE* impulsion = (MY_TYPE*) calloc(impulsion_size, sizeof( MY_TYPE ));
   int resultat = fread(impulsion, sizeof(MY_TYPE), impulsion_size, file_impulsion); 
   //for(int i = 0; i < impulsion_size ; i++){std::cout << "h[i] : " << impulsion[i] << "\n";}
   if (resultat != (int) impulsion_size)
   {printf("ATTENTION : Mauvaise importation de la réponse impulsionnelle\n");}
   fclose(file_impulsion);

   // Queue & Convolution
   unsigned int    convolution_size  = buffer_size + impulsion_size - 1;
   MY_TYPE*        convolution       = (MY_TYPE*) calloc(convolution_size, sizeof(MY_TYPE));
   unsigned int    queue_size        = impulsion_size - 1;
   MY_TYPE*        queue             = (MY_TYPE*) calloc(queue_size, sizeof(MY_TYPE));

   // FFT
   unsigned int fft_size       = (unsigned int)  get_nextpow2((int) convolution_size);
   MY_TYPE* buffer_fft_r       = (MY_TYPE*)      calloc(fft_size, sizeof(MY_TYPE));
   MY_TYPE* buffer_fft_i       = (MY_TYPE*)      calloc(fft_size, sizeof(MY_TYPE));
   MY_TYPE* impulsion_fft_r    = (MY_TYPE*)      calloc(fft_size, sizeof(MY_TYPE)); 
   MY_TYPE* impulsion_fft_i    = (MY_TYPE*)      calloc(fft_size, sizeof(MY_TYPE)); 
   memcpy(impulsion_fft_r, impulsion, impulsion_size * sizeof(MY_TYPE));
   fftr(impulsion_fft_r, impulsion_fft_i, fft_size);

   // Assignation structure
   Data data;
   data.buffer_size       = buffer_size;
   data.impulsion         = impulsion;
   data.impulsion_size    = impulsion_size;
   data.convolution       = convolution;
   data.queue             = queue;
   data.est_frequence     = est_frequence;
   data.fft_size          = fft_size;
   data.buffer_fft_r      = buffer_fft_r;
   data.buffer_fft_i      = buffer_fft_i;
   data.impulsion_fft_r   = impulsion_fft_r;
   data.impulsion_fft_i   = impulsion_fft_i;
   data.compteur_time     = 0;
   data.temps_reel_limite = (double) buffer_size / FS;


   if ( iDevice == 0 )
      iParams.deviceId = adac.getDefaultInputDevice();
   if ( oDevice == 0 )
      oParams.deviceId = adac.getDefaultOutputDevice();

   RtAudio::StreamOptions options;
   //options.flags |= RTAUDIO_NONINTERLEAVED;

   try {
      adac.openStream( &oParams, &iParams, FORMAT, fs, &buffer_size, 
      &inout, (void *) &data, &options );
   }
   catch ( RtAudioError& e ) {
      std::cout << '\n' << e.getMessage() << '\n' << std::endl;
      exit( 1 );
   }
   
   // Affichage des paramètres
   std::cout << "\n#########Affichage des paramètres#########"          << std::endl;
   std::cout << "Buffer size : "    << buffer_size                      << std::endl;
   std::cout << "Impulsion size : " << impulsion_size                   << std::endl;
   std::cout << "En fréquence : "   << (est_frequence ? "Oui" : "Non")  << std::endl; 

   try {
      adac.startStream();

      char input;
      std::cout << "\nRunning ... press <enter> to quit (buffer frames = " << buffer_size << ").\n";
      std::cin.get(input);

      // Stop the stream.
      adac.stopStream();
   }
   catch ( RtAudioError& e ) {
      std::cout << '\n' << e.getMessage() << '\n' << std::endl;
      goto cleanup;
   }

   cleanup:
   if ( adac.isStreamOpen() ) adac.closeStream();

   return 0;
}

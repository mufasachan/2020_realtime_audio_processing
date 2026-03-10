#include "Data.hpp"

Data::Data(size_t buffer_size, MY_TYPE* impulsion, size_t impulsion_size)
{
    if (impulsion == NULL) 
        printf("ATTENTION : Vecteur impulsion NULL\n");
    if (impulsion_size <= buffer_size) 
        printf("ATTENTION : L'impulsion est plus petite que le buffer\n");
    // Importation des données sur la taille des buffers et la taille de 
    this->buffer_size = buffer_size;
    this->buffer_bytes = buffer_size * N_CHANNELS * sizeof( MY_TYPE );
    this->impulsion = impulsion;
    this->impulsion_size = impulsion_size;
    // Création de la queue de taille M - 1 
    this->queue_size = impulsion_size - 1;
    this->queue = (MY_TYPE*) calloc(queue_size, sizeof( MY_TYPE));
}

Data::~Data()
{
    free(this->queue);
}

int Data::convolution_temps(MY_TYPE* buffer_entree, MY_TYPE* convolution)
/*
    Fais la convolution en temps entre le buffer d'entrée et le buffer de sortie.
    Retourne 0 si il n'y a pas eu d'erreur, sinon retourne non nul.

    Params : 
        [in]    (MYTYPE *) buffer_entree    : Le buffer qui va se faire convoluer
        [out]   (MYTYPE *) convolution      : La convolution entre l'impulsion 
        et le buffer d'entrée
*/
{
    size_t convolution_size = buffer_size + impulsion_size - 1;
    // Opération de convolution
    for(int i = 0; i ++ ; i < convolution_size)
    {
        // Déterminition du nombre de terme à sommer / multiplier
        int kmin = (i >= impulsion_size ? i - impulsion_size : 0 );
        int kmax = (i < buffer_size ? i : buffer_size );
        // Convolution 
        MY_TYPE temp = 0;
        for(int k = kmin; k++; k < kmax)
        {
            temp = temp + buffer_entree[k] * impulsion[i - k];
        }
        convolution[i] = temp;

        return 0; // No problem
    }
}

int Data::convolution_frequence(MY_TYPE* buffer_entree, MY_TYPE* convolution)
/*
    Fais la convolution en fréquence entre le buffer d'entrée et le buffer de sortie.
    Retourne 0 si il n'y a pas eu d'erreur, sinon retourne non nul.

    Params : 
        [in]    (MYTYPE *) buffer_entree    : Le buffer qui va se faire convoluer
        [out]   (MYTYPE *) convolution      : La convolution entre l'impulsion 
        et le buffer d'entrée
*/
{

}

int Data::gestion_queue(MY_TYPE* convolution, MY_TYPE* buffer_sortie)
/*
    On gère la queue en faisant deux choses : 
        1) On additionne les L premiers coefficient de la convolution avec les 
        L premiers coefficients de la queue dans le buffer de sortie
        2) On prepare la nouvelle queue :
            - On décale les M - 1 - L coefficient restant dans la queue et on 
            les mets au départ
            - On ajoute les M - 1 coefficients qui restent dans la convolution
            à la queue.
    
    Params : 

        [in] (MYTYPE *)     convolution     : La convolution entre l'impulsion
        et le buffer d'entrée
        [out] (MYTYPE *)    buffer_sortie   : Le buffer de sortie reverb 
*/
{
    // Étape 1 : Copie vers buffer sortie 
    MY_TYPE* somme = (MY_TYPE*) calloc(buffer_size, sizeof( MY_TYPE ));
    for(int i = 0; i < buffer_size; i++)
    {
        somme[i] = convolution[i] + queue[i];
    }
    memcpy(buffer_sortie, somme, buffer_bytes);
    // Étape 2 : Mis à jour de la queue
    // Décalage des M - 1 - L coefficient restant
    for(int i = 0; i < impulsion_size - 1 - buffer_size; i++)
    {
        queue[i] = queue[buffer_size + i];
    }
    // Ajout des M - 1 coefficient restant dans la convolution
    for(int i = 0; i < impulsion_size - 1 ; i++)
    {
        queue[i] = queue[i] + convolution[buffer_size - 1];
    }

    return 0; // No problem
}


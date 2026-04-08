#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <mpi.h>

void inicializaCadena(char *cadena, int n)
{
  int i;
  for(i=0; i<n/2; i++){
    cadena[i] = 'A';
  }
  for(i=n/2; i<3*n/4; i++){
    cadena[i] = 'C';
  }
  for(i=3*n/4; i<9*n/10; i++){
    cadena[i] = 'G';
  }
  for(i=9*n/10; i<n; i++){
    cadena[i] = 'T';
  }
}

int main(int argc, char *argv[])
{
    if(argc != 3){
        printf("Numero incorrecto de parametros\nLa sintaxis debe ser: program n L\n  program es el nombre del ejecutable\n  n es el tamaño de la cadena a generar\n  L es la letra de la que se quiere contar apariciones (A, C, G o T)\n");
        exit(1); 
    }

    int numprocs, rank;

    MPI_Init(&argc, &argv); // 2. initialize MPI environment
                            // and remove extra arguments

    MPI_Comm_size(MPI_COMM_WORLD, &numprocs); // 3. get number of processes
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);     // 4. get self rank
    
    int i, n, count=0;
    char *cadena;
    char L;

    if(rank == 0){

    }
    else{
        MPI_Recv(&n, 1, MPI_INT, 0, MPI_ANY_TAG, MPI_COMM_WORLD, MPI_STATUS_IGNORE); //ToDo: No creo que aquí el tag sea MPI_ANY_TAG
        MPI_Recv(&L, 1, MPI_CHAR, 0, MPI_ANY_TAG, MPI_COMM_WORLD, MPI_STATUS_IGNORE); //ToDo: No creo que aquí el tag sea MPI_ANY_TAG
    }
    

    for(i=rank; i<n; i+=numprocs){
        if(cadena[i] == L){
            count++;
        }
    }

    if(rank != 0){
        MPI_Send(&count, 1, MPI_INT, 0, MPI_ANY_TAG, MPI_COMM_WORLD); //ToDo: No creo que aquí el tal sea MPI_ANY_TAG
    }
    else{

    }

    MPI_Finalize(); // 5. wait for all processes
                    // and finalize MPI environment
}

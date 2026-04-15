#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <mpi.h>

void inicializaCadena(char *cadena, int n){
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

int main(int argc, char *argv[]){
  int numprocs, rank;
  int i, n, count=0;
  int count_total = 0;
  char *cadena;
  char L;

  if(argc != 3){
    printf("Numero incorrecto de parametros\nLa sintaxis debe ser: program n L\n  program es el nombre del ejecutable\n  n es el tamaño de la cadena a generar\n  L es la letra de la que se quiere contar apariciones (A, C, G o T)\n");
    exit(1); 
  }

  MPI_Init(&argc, &argv); // 2. initialize MPI environment
                          // and remove extra arguments

  MPI_Comm_size(MPI_COMM_WORLD, &numprocs); // 3. get number of processes
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);     // 4. get self rank
    
  if(rank == 0){
    //Lectura de argv
    n = atoi(argv[1]);
    L = *argv[2];
    //Bucle para enviar n y L a los procesos destino
    for (int destinos = 1; destinos < numprocs; destinos++){
      MPI_Send(&n, 1, MPI_INT, destinos, 1, MPI_COMM_WORLD);
      MPI_Send(&L, 1, MPI_CHAR, destinos, 2, MPI_COMM_WORLD);
    }
  }
  else{
    MPI_Recv(&n, 1, MPI_INT, 0, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE); 
    MPI_Recv(&L, 1, MPI_CHAR, 0, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE); 
  }

  cadena = (char *) malloc(n * sizeof(char));
  inicializaCadena(cadena, n);

  for(i=rank; i<n; i+=numprocs){
    if(cadena[i] == L){
      count++;
    }
  }

  if(rank == 0){
    count_total = count; // El 0 empieza sumando sus propias letras
    // Bucle para recibir los contadores de cada proceso destino y sumarlos
    for (int destinos = 1; destinos < numprocs; destinos++){
      int count_destino;
      MPI_Recv(&count_destino, 1, MPI_INT, destinos, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
      count_total += count_destino;
    }
    printf("El numero de apariciones de la letra %c es %d\n", L, count_total);
  }
  else {
    MPI_Send(&count, 1, MPI_INT, 0, 0, MPI_COMM_WORLD); 
  }
    
  MPI_Finalize(); // 5. wait for all processes
                  // and finalize MPI environment
  free(cadena);
  return 0;
}


//Parte 1: Sustituir comunicacion punto a punto por comunicacion colectiva de MPI:
  // 1. MPI_Bcast
  // 2. MPI_Reduce  

//Parte 2: Sustituir comunicacion punto a punto por implementaciones propias:
  // 1. MPI_Bcast -> MPI_Binomial_Colectiva con los mismos parametros que MPI_Bcast (root 0) -> Se asume que el root siempre es el proceso 0
  // 2. MPI_Reduce -> MPI_FlattreeColectiva con los mismos parametros que MPI_Reduce (operacion suma, raiz 0) -> Generalizar para cualquier raiz.
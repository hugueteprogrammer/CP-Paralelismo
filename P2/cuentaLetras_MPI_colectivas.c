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

int MPI_Binomial_Colectiva(void* data, int count, MPI_Datatype datatype, int root, MPI_Comm comm){
  int numprocs, rank;
  int error = MPI_SUCCESS;

  MPI_Comm_size(MPI_COMM_WORLD, &numprocs);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank); 

  for(int i = 1; i < numprocs; i = i * 2){
    if(rank < i){
      int destino = rank + i;
      if(destino < numprocs){
        error = MPI_Send(data, count, datatype, destino, 0, comm);
        if(error != MPI_SUCCESS){
          return error;
        }
      }
    }
    else if (rank >= i && rank < i * 2){
      int origen = rank - i;
      if(origen >= 0){
        error =MPI_Recv(data, count, datatype, origen, 0, comm, MPI_STATUS_IGNORE);
        if(error != MPI_SUCCESS){
          return error;
        }
      }
    }
  }
  return MPI_SUCCESS;
}

//Asumimos que la operacion es MPI_SUM y el tipo de dato MPI_INT
int MPI_FlattreeColectiva(int *buff, int *recvbuff, int count, int root, MPI_Comm comm){
  int numprocs, rank;
  int error = MPI_SUCCESS;

  MPI_Comm_size(MPI_COMM_WORLD, &numprocs);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank); 

  if(rank == root){
    *recvbuff = *buff; 

    for (int destinos = 1; destinos < numprocs; destinos++){
      int count_destino;
      error = MPI_Recv(&count_destino, count, MPI_INT, MPI_ANY_SOURCE, 0, comm, MPI_STATUS_IGNORE);
      if(error != MPI_SUCCESS){
        return error;
      }
      *recvbuff += count_destino;
    }
  }
  else{ 
    error = MPI_Send(buff, count, MPI_INT, root, 0, comm);
    if(error != MPI_SUCCESS){
      return error;
    }
  }
  return MPI_SUCCESS;
}

int main(int argc, char *argv[]){
  int numprocs, rank;
  int i, n, count = 0;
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
    n = atoi(argv[1]);
    L = *argv[2];
  }

  //MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
  //MPI_Bcast(&L, 1, MPI_CHAR, 0, MPI_COMM_WORLD);
  MPI_Binomial_Colectiva(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
  MPI_Binomial_Colectiva(&L, 1, MPI_CHAR, 0, MPI_COMM_WORLD);

  cadena = (char *) malloc(n * sizeof(char));
  inicializaCadena(cadena, n);

  for(i=rank; i<n; i+=numprocs){
    if(cadena[i] == L){
      count++;
    }
  }
  
  //MPI_Reduce(&count, &count_total, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
  MPI_FlattreeColectiva(&count, &count_total, 1, 0, MPI_COMM_WORLD);

  if(rank == 0)
    printf("El numero de apariciones de la letra %c es %d\n", L, count_total);
    
  MPI_Finalize(); // 5. wait for all processes
                  // and finalize MPI environment
  free(cadena);
  return 0;
}
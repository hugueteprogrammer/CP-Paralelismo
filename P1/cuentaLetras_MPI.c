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

    MPI_Init(&argc, &argv); // 2. initialize MPI environment
                            // and remove extra arguments

    MPI_Comm_size(MPI_COMM_WORLD, &numprocs); // 3. get number of processes
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);     // 4. get self rank
    
    // ... do stuff
    
    MPI_Finalize(); // 5. wait for all processes
                    // and finalize MPI environment
}

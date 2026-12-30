/* This came from my old matread.c program
 * the idea here is to read coordinates froma text file
 * where each line has a coordinate (usually x and y) */
#include<stdio.h>
#include<stdlib.h>
#include<string.h>

#define GBUF 8
#define WBUF 8
#define TOPLINES 2

typedef unsigned char boole;

typedef struct /* wseq_t */
{
    size_t *wln;
    size_t wsbuf;
    size_t quan;
    size_t lbuf; /* a buffer for the number of lines */
    size_t numl; /* number of lines, i.e. rows */
    size_t *wpla; /* words per line array: the number of words on each line */
} wseq_t;

wseq_t *create_wseq_t(size_t initsz)
{
    wseq_t *words=malloc(sizeof(wseq_t));
    words->wsbuf = initsz;
    words->quan = initsz;
    words->wln=calloc(words->wsbuf, sizeof(size_t));
    words->lbuf=WBUF;
    words->numl=0;
    words->wpla=calloc(words->lbuf, sizeof(size_t));
    return words;
}

void free_wseq(wseq_t *wa)
{
    free(wa->wln);
    free(wa->wpla);
    free(wa);
}

int *processinpf(char *fname, int *m, int *n)
{
    /* In order to make no assumptions, the file is treated as lines containing the same amount of words each,
     * except for lines starting with #, which are ignored (i.e. comments). These words are checked to make sure they contain only floating number-type
     * characters [0123456789+-.] only, one string variable is continually written over and copied into a growing floating point array each time */

    /* declarations */
    FILE *fp=fopen(fname,"r");
    int i;
    size_t couc /*count chars per line */, couw=0 /* count words */, oldcouw = 0;
    size_t coum=0;
    int c;
    boole inword=0;
    wseq_t *wa=create_wseq_t(GBUF);
    size_t bwbuf=WBUF;
    char *bufword=calloc(bwbuf, sizeof(char)); /* this is the string we'll keep overwriting. */
    size_t nc=0, nr=0; /* stay 0 if the header has no dimensions */

    int *mat=malloc(GBUF*sizeof(int));

    while( (c=fgetc(fp)) != EOF) {
        /*  take care of  */
        if( (c== '\n') | (c == ' ') | (c == '#')) {
            if( inword==1) { /* we end a word */
                wa->wln[couw]=couc;
                bufword[couc++]='\0';
                bufword = realloc(bufword, couc*sizeof(char)); /* normalize */
                if(couw==0 && (wa->numl!=0 || strcmp(bufword, "P1"))) {
                    fprintf(stderr, "Error. %s does not start with P1. This program is only for reading P1 pbm files\n", fname);
                    exit(EXIT_FAILURE);
                }
                if(wa->numl == TOPLINES-1) {
                    // beware couw has already counted hte first word, so it will be 1
                    if(couw==1)
                        nc=atoi(bufword);
                    else if(couw==2)
                        nr=atoi(bufword);
                } else if(wa->numl>=TOPLINES) {
                    mat[coum]=atoi(bufword);
                    coum++;
                }
                couc=0;
                couw++;
            }
            if(c=='#') { /* comment: skip to the end of the line */
                while( ((c=fgetc(fp)) != '\n') && (c != EOF) ) ;
                if(couw != oldcouw)
                    c='\n'; /* there were words before the comment, so this still counts as a line */
                else
                    c=' '; /* comment only: as if the line was not there */
            }
            if(c=='\n') {
                if(wa->numl == wa->lbuf-1) {
                    wa->lbuf += WBUF;
                    wa->wpla=realloc(wa->wpla, wa->lbuf*sizeof(size_t));
                    memset(wa->wpla+(wa->lbuf-WBUF), 0, WBUF*sizeof(size_t));
                }
                wa->wpla[wa->numl] = couw-oldcouw;
                oldcouw=couw;
                wa->numl++;
            }
            inword=0;
        } else if( (inword==0) && ( (c == 0x50) | (c == 0x2B) | (c == 0x2D) | (c == 0x2E) | ((c >= 0x30) && (c <= 0x39))) ) { /* deal with first character of new word, + and - also allowed */
            if(couw == wa->wsbuf-1) {
                wa->wsbuf += GBUF;
                wa->wln=realloc(wa->wln, wa->wsbuf*sizeof(size_t));
                mat=realloc(mat, wa->wsbuf*sizeof(float));
                for(i=wa->wsbuf-GBUF;i<wa->wsbuf;++i)
                    wa->wln[i]=0;
            }
            couc=0;
            bwbuf=WBUF;
            bufword=realloc(bufword, bwbuf*sizeof(char)); /* don't bother with memset, it's not necessary */
            bufword[couc++]=c; /* no need to check here, it's the first character */
            inword=1;
        } else if( (c == 0x2E) | (c == 0x50) | ((c >= 0x30) && (c <= 0x39)) ) {
            if(couc == bwbuf-1) { /* the -1 so that we can always add and extra (say 0) when we want */
                bwbuf += WBUF;
                bufword = realloc(bufword, bwbuf*sizeof(char));
            }
            bufword[couc++]=c;
        } else {
            printf("Error. Non-numeric+P character detected. This program is only for reading P1 pbm files\n"); 
            free_wseq(wa);
            exit(EXIT_FAILURE);
        }

    } /* end of big for statement */
    fclose(fp);

    /* header check: dimensions must be there and must agree with the number of pixels read */
    if(nc==0 || nr==0) {
        fprintf(stderr, "Error. %s has no valid \"width height\" on line 2.\n", fname);
        exit(EXIT_FAILURE);
    }
    /* no newline at end of file: the last pixel is still waiting in bufword */
    if(inword==1 && wa->numl>=TOPLINES) {
        bufword[couc]='\0';
        mat[coum++]=atoi(bufword);
        couw++;
    }
    if(coum%nc != 0 || coum/nc != nr) {
        fprintf(stderr, "Error. %s header says %zu x %zu, but %zu pixel values were read.\n", fname, nc, nr, coum);
        exit(EXIT_FAILURE);
    }

    free(bufword);

    /* normalization stage */
    wa->quan=couw;
    wa->wln = realloc(wa->wln, wa->quan*sizeof(size_t)); /* normalize */
    mat = realloc(mat, wa->quan*sizeof(int)); /* normalize */
    wa->wpla= realloc(wa->wpla, wa->numl*sizeof(size_t));

    // *m= wa->numl -TOPLINES;
    *m=nr;
    *n=nc; 
    free_wseq(wa);

    return mat;
}

void plainprt(int *mat, int m, int n)
{
    int i, j;
    // printf("Matrix is %i rows by %i columns and is as follows:\n", m, n); 
    // plain print:
    for(i=0;i<m;++i) {
        for(j=0;j<n;++j) 
            printf("%i", mat[i*n+j]);
        printf("\n"); 
    }
}

void plainprt2(int *mat, int m, int n)
{
    int i, j;
    // plain print:
    for(i=0;i<m;++i) {
        for(j=0;j<n;++j) 
            printf((mat[i*n+j]==0)? " " :"1");
        printf("\n"); 
    }
}

int main(int argc, char *argv[])
{
    /* argument accounting */
    if(argc!=2) {
        printf("Error. Pls supply argument (name of text file).\n");
        exit(EXIT_FAILURE);
    }

    int i, j, m, n;
    int *mat=processinpf(argv[1], &m, &n);

    plainprt2(mat, m, n);
    
    // transposed print: better on the eyes.
    // for(j=0;j<n;++j) {
    //     for(i=0;i<m;++i)
    //         printf("%i ", mat[i*n+j]);
    //     printf("\n"); 
    // }
    int prev, cou;
    // for(j=0;j<n;++j) {
    //     prev = mat[j]; // first row-number each time
    //     cou=1;
    //     for(i=1;i<m;++i) {
    //         if(prev==mat[i*n+j]) {
    //             cou++;
    //             if(i==(m-1))
    //                 printf("%ix%i ", prev, cou);
    //         } else {
    //             if(cou==1)
    //                 printf("%i ", prev);
    //             else
    //                 printf("%ix%i ", prev, cou);
    //             cou=1;
    //             prev=mat[i*n+j];
    //         }
    //     }
    //      printf("\n"); 
    // }

    free(mat);

    return 0;
}

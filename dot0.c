#include <leptonica/allheaders.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <input_image>\n", argv[0]);
        return 1;
    }

    PIX *pix = pixRead(argv[1]);
    int wid = pixGetWidth(pix);
    int hei = pixGetHeight(pix);
    printf("# width=%i height=%i\n", wid, hei);


    PIX *gray = pixConvertTo8(pix, 0);
    PIX *bin = pixThresholdToBinary(gray, 120);
    // pixInvert(bin, bin);

    BOXA *boxa = pixConnComp(bin, NULL, 8);

    int n = boxaGetCount(boxa);
    fprintf(stderr, "nbx=%i\n", n); 

    for (int i = 0; i < n; i++) {
        BOX *box = boxaGetBox(boxa, i, L_CLONE);

        l_int32 x, y, w, h;
        boxGetGeometry(box, &x, &y, &w, &h);

        int area = w * h;
        float aspect = (float)w / (float)h;
        // printf("bx%i: w=%if, h=%i\n",i, w, h); 

        // Reject regression line
        if (w > 30 && h <= 3) {
            boxDestroy(&box);
            continue;
        }

        // Reject very tiny noise
        // if (area < 3) {
        //     boxDestroy(&box);
        //     continue;
        // }
        // now print ... BUT let's not correct the coodinates
        // from matrix to graphable 
        // let that be the responsibility of the R script
        // this programs resposnbility is getting hte locations only.
        // printf("%4.2f,%4.2f\n", x + w/2.0, hei-y-h/2.0);
        printf("%4.2f,%4.2f\n", x + w/2.0, y+h/2.0);

        boxDestroy(&box);
    }

    pixDestroy(&bin);
    pixDestroy(&gray);
    pixDestroy(&pix);

    return 0;
}

/* This is how you draw with a given slope */
// from arro3a.c
#include <cairo/cairo.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

#define WHA 60
#define WHA2 20
#define LWID 2

int main (int argc, char *argv[])
{
    int w=640, h=640;

    cairo_surface_t *surf2 = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h); //twice as wide
    cairo_t *cr = cairo_create (surf2);
    cairo_rectangle (cr, 0, 0, w, h); /* arg explan: topleftcorner and size of shape  */
    cairo_set_source_rgba (cr, .9, .9, .9, 1); /*  final number is alpha, 1.0 is opaque */
    cairo_fill (cr);

    //arrow
    cairo_set_source_rgb (cr, 0, 0, 0);
    cairo_set_line_width (cr, LWID);

    float x1=w/4, y1=h/4;
    cairo_move_to (cr, x1, y1);

   // now get some 2 parallel lines going
   float slope=-.33;
   float xsep=100;
   float x3= x1+xsep;
   float y3= y1+xsep*slope;
   cairo_line_to (cr, x3, y3);

   float dx =x3-x1;
   float dy =y3-y1;
   printf("dx=%4.4f dy=%4.4f\n", dx, dy);

   float norm=sqrt(dx*dx+dy*dy);
   float udx=dx/norm; //unit change in x
   float udy=dy/norm;

   float x4= x3+udy*20;
   float y4= y3-udx*20;
   cairo_line_to (cr, x4, y4);
    cairo_stroke (cr);

    cairo_destroy (cr);

    cairo_surface_write_to_png (surf2, "line.png");
    cairo_surface_destroy (surf2);

    return 0;
}

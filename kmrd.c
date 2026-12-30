/* kmrd.c: read one arm of a Kaplan-Meier plot from a colour image, using leptonica.
 *
 * The curve only ever goes down, so going down the image row by row:
 * - the rightmost curve pixel of a row is the (right edge of the) next vertical, i.e. the time of the next drop
 * - the row where this right edge jumps to the right is (the top edge of) a horizontal, i.e. a survival level.
 * That way very short steps, where horizontals are only a few pixels long, can also be read.
 * The censoring dots spoil the right edge: they are located first, and the rows they spoil are ignored.
 * If a level is hidden by a dot, then the centre of the dot gives it, as dots are placed on the curve.
 *
 * Assumptions: black axes with ticks outside them, y going from 0 to 1, x starting at 0,
 * each arm having its own colour, and no gridlines. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <leptonica/allheaders.h>

#define GBUF 32
#define DARK 90 /* how dark must the axes be. 0 is white, 255 is black */
#define MINCC 30 /* smaller patches of the right colour are fringes of the text */
#define PALE 0.8 /* anything covered this much counts as fully covered, when looking for dots */
#define MINDOT 0.12 /* a dot must add at least this part of its area to be believed */
#define MINVIS 0.5 /* and at least this part of it must be visible */
#define SAMEX 0.8 /* edges closer than this in x are the same edge */

#define CONDREALLOC(x, b, c, a, t); \
    if((x)>=((b)-1)) { \
        (b) += (c); \
        (a)=realloc((a), (b)*sizeof(t)); \
    }

typedef struct /* pt_t: a point, in pixels */
{
    float x, y;
} pt_t;

typedef struct /* ptc_t: container for points */
{
    int bf, sz;
    pt_t *p;
} ptc_t;

typedef struct /* plat_t: consecutive rows with the same right edge */
{
    int y0, y1;
    float x;
} plat_t;

typedef struct /* img_t */
{
    int w, h;
    float *cov; /* how much of the pixel is covered by the arm's colour, 0 to 1 */
    float *ink; /* how much of it is covered by anything at all, 0 to 1 */
    unsigned char *dk; /* darkness */
    unsigned char *on; /* is it part of the curve? */
} img_t;

typedef struct /* axes_t: pixel positions of the first and last ticks */
{
    float x0, x1, y0, y1; /* y0 is where survival is 0, so y0>y1 */
    int col, row; /* the lines themselves */
} axes_t;

ptc_t *crea_ptc(void)
{
    ptc_t *c=malloc(sizeof(ptc_t));
    c->bf=GBUF;
    c->sz=0;
    c->p=malloc(c->bf*sizeof(pt_t));
    return c;
}

void add_ptc(ptc_t *c, float x, float y)
{
    CONDREALLOC(c->sz, c->bf, GBUF, c->p, pt_t);
    c->p[c->sz].x=x;
    c->p[c->sz++].y=y;
}

void free_ptc(ptc_t *c)
{
    free(c->p);
    free(c);
}

void die(const char *msg)
{
    fprintf(stderr, "Error. %s\n", msg);
    exit(EXIT_FAILURE);
}

int cmpf(const void *a, const void *b)
{
    float d=*(const float*)a - *(const float*)b;
    return (d>0) - (d<0);
}

int cmppt(const void *a, const void *b) /* by x, then by y */
{
    const pt_t *p=a, *q=b;
    if(p->x != q->x)
        return (p->x > q->x)? 1 : -1;
    return (p->y > q->y) - (p->y < q->y);
}

float median(float *v, int n)
{
    qsort(v, n, sizeof(float), cmpf);
    return (n%2)? v[n/2] : (v[n/2-1]+v[n/2])/2;
}

img_t *readimg(char *fname, int r, int g, int b)
{
    PIX *pix0=pixRead(fname);
    if(pix0==NULL)
        die("Could not read the image.");
    PIX *pix1=pixRemoveAlpha(pix0); /* blends with white */
    PIX *pix=pixConvertTo32(pix1);
    img_t *im=malloc(sizeof(img_t));
    int i, j, k, sz;
    im->w=pixGetWidth(pix);
    im->h=pixGetHeight(pix);
    sz=im->w*im->h;
    im->cov=calloc(sz, sizeof(float));
    im->ink=calloc(sz, sizeof(float));
    im->dk=calloc(sz, sizeof(unsigned char));
    im->on=calloc(sz, sizeof(unsigned char));

    /* colours are treated as vectors going away from white: the direction is the hue and
     * the length is how much of the pixel is covered (antialiasing) */
    float v[3]={255-r, 255-g, 255-b}, d[3], a, dd, rr;
    float vv=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    l_int32 pr, pg, pb;
    l_uint32 *data=pixGetData(pix), *line;
    int wpl=pixGetWpl(pix);
    for(i=0;i<im->h;++i) {
        line=data+i*wpl;
        for(j=0;j<im->w;++j) {
            extractRGBValues(line[j], &pr, &pg, &pb);
            d[0]=255-pr; d[1]=255-pg; d[2]=255-pb;
            k=i*im->w+j;
            im->dk[k]=255-L_MAX(pr, L_MAX(pg, pb));
            dd=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
            im->ink[k]=L_MIN(1., sqrt(dd/vv));
            a=(d[0]*v[0]+d[1]*v[1]+d[2]*v[2])/vv;
            rr=dd-a*a*vv; /* squared distance to the hue line */
            if(rr < .22*.22*dd)
                im->cov[k]=L_MIN(1., a);
        }
    }
    pixDestroy(&pix0);
    pixDestroy(&pix1);
    pixDestroy(&pix);
    return im;
}

void free_img(img_t *im)
{
    free(im->cov);
    free(im->ink);
    free(im->dk);
    free(im->on);
    free(im);
}

/* centres of the dark runs along a line of pixels. st is the step in memory between them */
int ticks(unsigned char *dk, int st, int n, float *t, int mxt)
{
    int i=0, j, k, nt=0;
    float s, sw, w;
    while(i<n) {
        if(dk[i*st]<=DARK) {
            i++;
            continue;
        }
        for(j=i; j<n && dk[j*st]>DARK; ++j) ;
        for(s=0, sw=0, k=L_MAX(0, i-3); k<L_MIN(n, j+3); ++k) {
            w=L_MAX(0, dk[k*st]-15);
            s+=w*k;
            sw+=w;
        }
        if(nt<mxt)
            t[nt++]=s/sw;
        i=j;
    }
    return nt;
}

void chkticks(float *t, int n, const char *nam)
{
    int i;
    float st=(t[n-1]-t[0])/(n-1), e, mx=0;
    for(i=0;i<n;++i) {
        e=fabs(t[i]-t[0]-i*st);
        mx=L_MAX(mx, e);
    }
    fprintf(stderr, "%s axis: %i ticks from %.2f to %.2f, uneven by at most %.2f pixels\n", nam, n, t[0], t[n-1], mx);
    if(mx>.1*st)
        die("Ticks are not evenly spaced, so the axes were probably not found properly.");
}

/* The axes are the darkest column and the darkest row, frames around the figure (at the borders) excluded. */
axes_t findaxes(img_t *im)
{
    axes_t ax={0};
    int i, j, c, mx, bx=.03*im->w, by=.03*im->h;
    for(mx=0, j=bx; j<im->w-bx; ++j) {
        for(c=0, i=by; i<im->h-by; ++i)
            c+=im->dk[i*im->w+j]>170;
        if(c>mx) {
            mx=c;
            ax.col=j;
        }
    }
    if(mx<im->h/4)
        die("No y axis found.");
    for(mx=0, i=by; i<im->h-by; ++i) {
        for(c=0, j=bx; j<im->w-bx; ++j)
            c+=im->dk[i*im->w+j]>170;
        if(c>mx) {
            mx=c;
            ax.row=i;
        }
    }
    if(mx<im->w/4)
        die("No x axis found.");

    /* ticks: look just outside the axes. */
    float t[256];
    int off=L_MAX(5, .004*im->w), n;
    int st=L_MAX(0, ax.col-off), nd=im->w-bx;
    n=ticks(im->dk+(ax.row+off)*im->w+st, 1, nd-st, t, 256);
    if(n<2)
        die("No ticks found on x axis.");
    chkticks(t, n, "x");
    ax.x0=t[0]+st;
    ax.x1=t[n-1]+st;
    n=ticks(im->dk+by*im->w+ax.col-off, im->w, L_MIN(im->h, ax.row+off)-by, t, 256);
    if(n<2)
        die("No ticks found on y axis.");
    chkticks(t, n, "y");
    ax.y1=t[0]+by;
    ax.y0=t[n-1]+by;
    return ax;
}

/* Set im->on for pixels which are at least half covered and in patches of a reasonable size */
void setcurve(img_t *im, axes_t ax)
{
    int i, j, k, q, di, dj, n, h, w=im->w;
    int y0=L_MAX(1, ax.y1-.02*im->h), y1=ax.row-2, x0=L_MAX(1, ax.col-.01*w), x1=L_MIN(w-2, ax.x1+.01*w);
    int *st=malloc(w*im->h*sizeof(int));
    unsigned char *seen=calloc(w*im->h, sizeof(unsigned char));
    for(i=y0;i<y1;++i)
        for(j=x0;j<x1;++j)
            im->on[i*w+j]=im->cov[i*w+j]>.5;
    for(i=y0;i<y1;++i)
        for(j=x0;j<x1;++j) {
            if(!im->on[i*w+j] || seen[i*w+j])
                continue;
            st[0]=i*w+j;
            seen[i*w+j]=1;
            for(h=0, n=1; h<n; ++h) /* flood fill */
                for(di=-1;di<2;++di)
                    for(dj=-1;dj<2;++dj) {
                        q=st[h]+di*w+dj;
                        if(im->on[q] && !seen[q]) {
                            seen[q]=1;
                            st[n++]=q;
                        }
                    }
            if(n<MINCC)
                for(k=0;k<n;++k)
                    im->on[st[k]]=0;
        }
    free(st);
    free(seen);
}

/* line thickness: median length of the vertical runs, as most columns have a horizontal in them */
float thickness(img_t *im)
{
    int i, j, k, n=0;
    float *v=malloc(im->w*sizeof(float)), s;
    for(j=0;j<im->w;++j) {
        for(i=0; i<im->h && !im->on[i*im->w+j]; ++i) ;
        if(i==im->h)
            continue;
        s=0;
        for(k=i; k<im->h && im->on[k*im->w+j]; ++k)
            s+=1;
        /* the partly covered pixels at both ends */
        if(i>0 && k<im->h) {
            float a=im->cov[(i-1)*im->w+j], b=im->cov[i*im->w+j], c=im->cov[(k-1)*im->w+j], d=im->cov[k*im->w+j];
            s+=-1 + (b-.5)/(b-a+1e-6) + (c-.5)/(c-d+1e-6);
        }
        v[n++]=s;
    }
    if(n<10)
        die("Hardly any pixels of that colour.");
    s=median(v, n);
    free(v);
    return s;
}

/* How well do discs of radius r fit? Colour inside counts for them, background strongly against them, and
 * anything else (the other arm drawn on top, the axis) is neutral. */
float discscore(img_t *im, ptc_t *d, int from, float r)
{
    int i, j, k, m, in;
    float s=0, dx, dy;
    float x0=1e9, x1=-1, y0=1e9, y1=-1;
    for(k=from;k<d->sz;++k) {
        x0=L_MIN(x0, d->p[k].x); x1=L_MAX(x1, d->p[k].x);
        y0=L_MIN(y0, d->p[k].y); y1=L_MAX(y1, d->p[k].y);
    }
    for(i=L_MAX(0, y0-r-1); i<=L_MIN(im->h-1, y1+r+1); ++i)
        for(j=L_MAX(0, x0-r-1); j<=L_MIN(im->w-1, x1+r+1); ++j) {
            for(in=0, k=from; k<d->sz && !in; ++k) {
                dx=j-d->p[k].x;
                dy=i-d->p[k].y;
                in=(dx*dx+dy*dy<=r*r);
            }
            if(in) {
                m=i*im->w+j;
                /* dots can be a bit paler than the line, hence PALE */
                s+=L_MIN(1., im->cov[m]/PALE)-3*(1-L_MIN(1., im->ink[m]/PALE));
            }
        }
    return s;
}

/* which part of a disc has the arm's colour */
float visible(img_t *im, pt_t d, float r)
{
    int i, j, n=0, v=0;
    for(i=L_MAX(0, d.y-r); i<=L_MIN(im->h-1, d.y+r); ++i)
        for(j=L_MAX(0, d.x-r); j<=L_MIN(im->w-1, d.x+r); ++j)
            if((j-d.x)*(j-d.x)+(i-d.y)*(i-d.y)<=r*r) {
                n++;
                v+=im->on[i*im->w+j];
            }
    return (float)v/n;
}

/* Patches which are thicker than the line are dots. Returns their centres, and their radius in *rad */
ptc_t *finddots(img_t *im, float thk, float *rad)
{
    int w=im->w, h=im->h, i, j, k, q, di, dj, n, hd, ncc=0;
    int r=(int)(.85*thk+.5);
    unsigned char *er=calloc(w*h, 1), *op=calloc(w*h, 1), ok;
    for(i=r;i<h-r;++i)
        for(j=r;j<w-r;++j) {
            if(!im->on[i*w+j])
                continue;
            for(ok=1, di=-r; di<=r && ok; ++di)
                for(dj=-r; dj<=r && ok; ++dj)
                    if(di*di+dj*dj<=r*r+r && !im->on[(i+di)*w+j+dj])
                        ok=0;
            if(ok)
                for(di=-r; di<=r; ++di)
                    for(dj=-r; dj<=r; ++dj)
                        if(di*di+dj*dj<=r*r+r)
                            op[(i+di)*w+j+dj]=1;
        }
    free(er);

    /* bounding boxes of the patches */
    int bbf=GBUF, *bx=malloc(4*bbf*sizeof(int)), *st=malloc(w*h*sizeof(int));
    float *sz=malloc(bbf*sizeof(float));
    for(i=0;i<w*h;++i) {
        if(op[i]!=1)
            continue;
        if(ncc==bbf) {
            bbf+=GBUF;
            bx=realloc(bx, 4*bbf*sizeof(int));
            sz=realloc(sz, bbf*sizeof(float));
        }
        int *b=bx+4*ncc;
        b[0]=w; b[1]=0; b[2]=h; b[3]=0;
        st[0]=i;
        op[i]=2;
        for(hd=0, n=1; hd<n; ++hd) {
            b[0]=L_MIN(b[0], st[hd]%w); b[1]=L_MAX(b[1], st[hd]%w);
            b[2]=L_MIN(b[2], st[hd]/w); b[3]=L_MAX(b[3], st[hd]/w);
            for(di=-1;di<2;++di)
                for(dj=-1;dj<2;++dj) {
                    q=st[hd]+di*w+dj;
                    if(q>=0 && q<w*h && op[q]==1) {
                        op[q]=2;
                        st[n++]=q;
                    }
                }
        }
        ncc++;
    }

    ptc_t *all=crea_ptc();
    for(n=0, k=0; k<ncc; ++k) { /* the radius comes from round patches only */
        int bw=bx[4*k+1]-bx[4*k]+1, bh=bx[4*k+3]-bx[4*k+2]+1;
        if(abs(bw-bh)<=2)
            sz[n++]=(bw+bh)/4.;
    }
    *rad= n? median(sz, n) : 0;
    if(n==0 || *rad<.8*thk) { /* no censoring dots in this plot */
        *rad=0;
        ncc=0;
    }

    /* fit discs to each patch: as many as are needed to explain it */
    float R=*rad, area=M_PI*R*R, s, best, bestx=0, besty=0, prev, x, y, step;
    for(k=0;k<ncc;++k) {
        int *b=bx+4*k, from=all->sz, moved;
        prev=0;
        while(1) {
            add_ptc(all, 0, 0);
            pt_t *p=all->p+all->sz-1;
            best=-1e9;
            for(y=b[2]-3; y<=b[3]+3; y+=1)
                for(x=b[0]-3; x<=b[1]+3; x+=1) {
                    p->x=x;
                    p->y=y;
                    s=discscore(im, all, from, R);
                    if(s>best) {
                        best=s;
                        bestx=x;
                        besty=y;
                    }
                }
            p->x=bestx;
            p->y=besty;
            /* fine tune all of the discs of this patch together */
            for(step=1; step>.1; step/=2)
                do {
                    moved=0;
                    for(q=from;q<all->sz;++q)
                        for(di=-1;di<2;++di)
                            for(dj=-1;dj<2;++dj) {
                                pt_t o=all->p[q];
                                all->p[q].x+=dj*step;
                                all->p[q].y+=di*step;
                                s=discscore(im, all, from, R);
                                if(s>best+1e-3) {
                                    best=s;
                                    moved=1;
                                } else
                                    all->p[q]=o;
                            }
                } while(moved);
            if(best-prev < MINDOT*area) { /* this one did not explain much: not a dot */
                all->sz--;
                break;
            }
            prev=best;
        }
    }
    for(n=0, k=0; k<all->sz; ++k) { /* mostly hidden ones could as well be a corner of the curve */
        s=visible(im, all->p[k], R);
        if(getenv("KMDBG"))
            fprintf(stderr, "dot at %.2f, %.2f visible %.2f\n", all->p[k].x, all->p[k].y, s);
        if(s>=MINVIS)
            all->p[n++]=all->p[k];
    }
    all->sz=n;
    qsort(all->p, all->sz, sizeof(pt_t), cmppt);
    free(op);
    free(bx);
    free(sz);
    free(st);
    return all;
}

/* Right edge of the curve on row i, or -1 if there is none, or if it is spoiled by a dot or by the other arm */
float rightedge(img_t *im, int i, ptc_t *dots, float R)
{
    int j, k, w=im->w;
    float dx, dy, a, b;
    for(j=w-4; j>=0 && !im->on[i*w+j]; --j) ;
    if(j<0)
        return -1;
    for(k=0;k<dots->sz;++k) {
        dx=j-dots->p[k].x;
        dy=i-dots->p[k].y;
        if(dx*dx+dy*dy<=(R+2)*(R+2))
            return -1;
    }
    if(im->ink[i*w+j+3]>.5)
        return -1;
    a=im->cov[i*w+j];
    b=im->cov[i*w+j+1];
    return j+(a-.5)/(a-b+1e-6);
}

plat_t *plateaus(img_t *im, ptc_t *dots, float R, float thk, int *np)
{
    int i, j, k, n=0, bf=GBUF, mnrows=L_MAX(3, .4*thk);
    plat_t *pl=malloc(bf*sizeof(plat_t));
    float *re=malloc(im->h*sizeof(float)), *v=malloc(im->h*sizeof(float));
    for(i=0;i<im->h;++i)
        re[i]=rightedge(im, i, dots, R);
    for(i=0;i<im->h;i=j) {
        j=i+1;
        if(re[i]<0)
            continue;
        while(j<im->h && re[j]>=0 && fabs(re[j]-re[j-1])<.5 && fabs(re[j]-re[i])<SAMEX)
            j++;
        if(j-i<mnrows)
            continue;
        for(k=i;k<j;++k)
            v[k-i]=re[k];
        float x=median(v, j-i);
        if(n && x<pl[n-1].x+SAMEX) {
            /* same vertical seen again after a dot. Survival cannot go back in time, so
             * anything to the left is a leftover from something else. */
            if(x>pl[n-1].x-SAMEX)
                pl[n-1].y1=j-1;
            continue;
        }
        CONDREALLOC(n, bf, GBUF, pl, plat_t);
        pl[n].y0=i;
        pl[n].y1=j-1;
        pl[n++].x=x;
    }
    free(re);
    free(v);
    *np=n;
    return pl;
}

/* Survival level (as y pixel) between two verticals whose right edges are xa and xb: median of the middle of the
 * horizontal line over the columns where it can be seen clean of dots. -1 if there are not enough of those. */
float horizontal(img_t *im, float xa, float xb, int ya, int yb, float thk, ptc_t *dots, float R)
{
    int i, j, k, n=0, w=im->w, ok;
    float *v=malloc(w*sizeof(float)), a, b;
    for(j=(int)(xa+2); j<=xb-thk-2 && j<w-1; ++j) {
        for(ok=1, k=0; k<dots->sz && ok; ++k)
            ok= fabs(dots->p[k].x-j)>R+2 || dots->p[k].y<ya-R || dots->p[k].y>yb+R;
        if(!ok)
            continue;
        for(i=L_MAX(1, ya); i<=yb && !im->on[i*w+j]; ++i) ;
        for(k=i; k<=yb && im->on[k*w+j]; ++k) ;
        if(i==L_MAX(1, ya) || i>yb || k>yb || fabs(k-i-thk)>2)
            continue;
        a=i-(im->cov[i*w+j]-.5)/(im->cov[i*w+j]-im->cov[(i-1)*w+j]+1e-6);
        b=k-1+(im->cov[(k-1)*w+j]-.5)/(im->cov[(k-1)*w+j]-im->cov[k*w+j]+1e-6);
        v[n++]=(a+b)/2;
    }
    a= n>=3? median(v, n) : -1;
    free(v);
    return a;
}

/* Survival level after vertical k. *how says where it came from */
float findlevel(img_t *im, axes_t ax, plat_t *pl, int np, int k, float thk, ptc_t *dots, float R, char *how)
{
    int i, c, last=(k==np-1);
    int ya=pl[k].y1, yb= last? ax.row : pl[k+1].y0;
    float xb= last? ax.x1+thk : pl[k+1].x, lev, a, b;

    if(last && yb-ya<2*thk) {
        *how='0'; /* goes all the way down */
        return ax.y0;
    }
    lev=horizontal(im, pl[k].x, xb, ya-thk, last? yb-3 : yb+2*thk, thk, dots, R);
    if(lev>0) {
        *how='h';
        return lev;
    }
    /* too short, but its top edge is where the right edge jumps, if no dot is in the way */
    if(!last && yb-ya<=thk+2) {
        c=(int)((pl[k].x+xb)/2+.5);
        for(i=ya-1; i<=yb+1 && !im->on[i*im->w+c]; ++i) ;
        if(i>ya-1 && i<=yb+1) {
            a=im->cov[(i-1)*im->w+c];
            b=im->cov[i*im->w+c];
            *how='e';
            return i-(b-.5)/(b-a+1e-6)+thk/2;
        }
    }
    /* Hidden by dots, and these are on the curve. Of several levels, this is the first: see addlevels() for the others */
    lev=-1;
    for(i=0;i<dots->sz;++i) {
        pt_t d=dots->p[i];
        if(d.y<ya || d.y>yb+thk || d.x<pl[k].x-thk-1 || d.x>xb+1)
            continue;
        if(lev<0 || d.y<lev)
            lev=d.y;
    }
    if(lev>0) {
        *how='d';
        return lev;
    }
    *how='?';
    return (ya+yb+thk)/2;
}

typedef struct /* out_t: a line of output */
{
    float x, y;
    int cens;
} out_t;

int cmpout(const void *a, const void *b) /* in the order of the curve: by level, then the drop to it, then the dots on it */
{
    const out_t *p=a, *q=b;
    if(p->y != q->y)
        return (p->y > q->y)? 1 : -1;
    if(p->cens != q->cens)
        return p->cens-q->cens;
    return (p->x > q->x) - (p->x < q->x);
}

/* Put each dot on its level, going down the curve. A dot which is not on any known level shows one more: either
 * - it is part of the way down a vertical: more than one drop at that time (within a pixel) with a censoring in between
 * - or there is a vertical hidden among the dots, somewhere between the last dot above and this one.
 * o has the drops already, and enough space. Returns the new number of elements. */
int addlevels(out_t *o, int np, axes_t ax, ptc_t *dots, float thk, int *nsplit)
{
    int i, k, n=np, kb;
    float mn, y, top;
    pt_t *p=malloc((dots->sz+1)*sizeof(pt_t)), t;
    for(i=0;i<dots->sz;++i) { /* order by y, then x */
        p[i].x=dots->p[i].y;
        p[i].y=dots->p[i].x;
    }
    qsort(p, dots->sz, sizeof(pt_t), cmppt);
    for(i=0;i<dots->sz;++i) {
        t.x=p[i].y;
        t.y=p[i].x;
        mn=fabs(t.y-ax.y1); /* survival still 1 */
        y=ax.y1;
        for(k=0;k<n;++k)
            if(!o[k].cens && fabs(t.y-o[k].y)<mn) {
                mn=fabs(t.y-o[k].y);
                y=o[k].y;
            }
        if(mn>.6*thk) {
            y=t.y;
            /* the next known drop, and the last dot above */
            for(kb=0; kb<np-1 && o[kb].y<y; ++kb) ;
            for(top=-1, k=0; k<n; ++k)
                if(o[k].cens && o[k].y<y && (kb==0 || o[k].y>=o[kb-1].y-.1))
                    top=L_MAX(top, o[k].x);
            o[n].x=o[kb].x;
            if(top>=0 && t.x<o[kb].x-1.5)
                o[n].x=(top+L_MAX(t.x, top))/2;
            o[n].y=y;
            o[n++].cens=0;
            (*nsplit)++;
        }
        o[n].x=t.x;
        o[n].y=y;
        o[n++].cens=1;
    }
    free(p);
    return n;
}

int main(int argc, char *argv[])
{
    unsigned int r, g, b;
    if(argc!=4 || strlen(argv[3])!=6 || sscanf(argv[3], "%2x%2x%2x", &r, &g, &b)!=3 || atof(argv[2])<=0) {
        fprintf(stderr, "Usage: %s <image> <value at the last x tick> <colour of the arm, as RRGGBB>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    float xmax=atof(argv[2]);
    int i, k, np, n=0, nsplit=0;

    img_t *im=readimg(argv[1], r, g, b);
    axes_t ax=findaxes(im);
    setcurve(im, ax);
    float thk=thickness(im), R;
    ptc_t *dots=finddots(im, thk, &R);
    plat_t *pl=plateaus(im, dots, R, thk, &np);

    out_t *o=malloc((np+2*dots->sz)*sizeof(out_t));
    char *how=malloc(np+1);
    for(k=0;k<np;++k) {
        o[n].x=pl[k].x-thk/2;
        o[n].y=findlevel(im, ax, pl, np, k, thk, dots, R, how+k);
        o[n++].cens=0;
        if(how[k]=='?')
            fprintf(stderr, "Warning: level after the drop at %.2f is hidden (rows %i to %i), the middle was taken.\n",
                    (o[n-1].x-ax.x0)*xmax/(ax.x1-ax.x0), pl[k].y1, pl[k].y1+(int)(2*(o[n-1].y-pl[k].y1)));
        if(getenv("KMDBG"))
            fprintf(stderr, "drop %i: right edge %.2f on rows %i-%i, level at row %.2f (%c)\n", k, pl[k].x, pl[k].y0, pl[k].y1, o[n-1].y, how[k]);
    }

    n=addlevels(o, np, ax, dots, thk, &nsplit);
    qsort(o, n, sizeof(out_t), cmpout);
    fprintf(stderr, "line thickness %.2f, %i dots of radius %.2f, %i drops (%i split by a dot)\n", thk, dots->sz, R, np+nsplit, nsplit);

    printf("# width=%i height=%i\n", im->w, im->h);
    printf("type,time,surv\n");
    for(i=0;i<n;++i)
        printf("%s,%.3f,%.4f\n", o[i].cens? "censor" : "event", fabs((o[i].x-ax.x0)*xmax/(ax.x1-ax.x0)), fabs((o[i].y-ax.y0)/(ax.y1-ax.y0)));

    free(how);
    free(o);
    free(pl);
    free_ptc(dots);
    free_img(im);
    return 0;
}

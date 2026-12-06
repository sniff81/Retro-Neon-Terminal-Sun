
#include <ncurses.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <unistd.h>

/* ==========================================
   CONFIGURATION
   ========================================== */

/* Stripe movement speed */
#define STRIPE_SPEED 0.01

/* Animation frame delay in milliseconds */
#define FRAME_DELAY 60

/* Number of horizontal stripes */
#define STRIPE_COUNT 6

/* Stripe thickness */
#define STRIPE_THICKNESS 0.055

/* Distance between stripes */
#define STRIPE_SPACING 0.125

/* Radial fade starting point */
#define FADE_START 0.65


/* ==========================================
   RGB COLOR SYSTEM
   ========================================== */

typedef struct {
    int r, g, b;
} RGB;

static RGB mix(RGB a, RGB b, double t)
{
    RGB c;

    c.r = (int)(a.r + (b.r - a.r) * t);
    c.g = (int)(a.g + (b.g - a.g) * t);
    c.b = (int)(a.b + (b.b - a.b) * t);

    return c;
}

static RGB gradient(double t)
{
    RGB yellow = {255, 225, 0};
    RGB orange = {255, 105, 35};
    RGB red    = {255, 55, 65};
    RGB pink   = {255, 0, 105};

    if (t < 0.48)
        return mix(yellow, orange, t / 0.48);

    if (t < 0.76)
        return mix(orange, red, (t - 0.48) / 0.28);

    return mix(red, pink, (t - 0.76) / 0.24);
}


/* ==========================================
   RADIAL FADE
   ========================================== */

static double smoothstep(double a, double b, double x)
{
    double t = (x - a) / (b - a);

    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    return t * t * (3.0 - 2.0 * t);
}

static RGB radial_fade(RGB c, double distance)
{
    double fade = 1.0 -
        smoothstep(FADE_START, 1.0, distance);

    c.r = (int)(c.r * fade);
    c.g = (int)(c.g * fade);
    c.b = (int)(c.b * fade);

    return c;
}


/* ==========================================
   CONTINUOUS DOWNWARD STRIPES
   ========================================== */

static int stripe(double t, double phase)
{
    /*
       Never draw stripes in the upper half.
    */

    if (t < 0.50)
        return 0;

    /*
       Map lower half to 0.0 - 0.5.
    */

    double position = t - 0.50;

    /*
       Continuous downward movement.

       Positive phase means downward.
       Modulo makes stripes re-enter at the top
       of the lower half after reaching the bottom.
    */

    double distance = fmod(
        position - phase + STRIPE_SPACING,
        STRIPE_SPACING
    );

    if (distance < 0.0)
        distance += STRIPE_SPACING;

    /*
       Four permanently visible repeating stripes.
    */

    if (distance < STRIPE_THICKNESS / 2.0 ||
        distance > STRIPE_SPACING - STRIPE_THICKNESS / 2.0)
        return 1;

    return 0;
}


/* ==========================================
   SUN RENDERING
   ========================================== */

static void draw_sun(double stripe_phase)
{
    int rows, cols;

    getmaxyx(stdscr, rows, cols);

    /*
       Calculate maximum circular dimensions.
       Two terminal columns per horizontal pixel.
    */

    int ry = (rows - 2) / 2;
    int max_radius = (cols - 2) / 4;

    if (ry > max_radius)
        ry = max_radius;

    if (ry < 3)
        return;

    int rx = ry;

    int height = ry * 2 + 1;
    int width = (rx * 2 + 1) * 2;

    /*
       Exact center positioning.
    */

    int top = (rows - height) / 2;
    int left = (cols - width) / 2;

    /*
       Begin synchronized frame.
    */

    printf("\033[?2026h");

    for (int y = -ry; y <= ry; y++)
    {
        double ny = (double)y / ry;

        double inside = 1.0 - ny * ny;

        if (inside < 0.0)
            continue;

        /*
           Calculate circular horizontal extent.
        */

        int extent = (int)(rx * sqrt(inside));

        double t = (double)(y + ry) / (double)height;

        int screen_y = top + y + ry;

        int row_left = left + (rx - extent) * 2;

        /*
           Position cursor at the beginning of row.
        */

        printf("\033[%d;%dH",
               screen_y + 1,
               row_left + 1);

        /*
           Determine whether this row is a stripe.
        */

        int cutout = stripe(t, stripe_phase);

        for (int x = -extent; x <= extent; x++)
        {
            /*
               Black stripe.
               Explicit RGB black background.
            */

            if (cutout)
            {
                printf("\033[48;2;0;0;0m  ");
                continue;
            }

            /*
               Calculate radial distance.
            */

            double nx = (double)x / rx;

            double distance = sqrt(
                nx * nx + ny * ny
            );

            /*
               Vertical color gradient.
            */

            RGB c = gradient(t);

            /*
               Fade outer edges to black.
            */

            c = radial_fade(c, distance);

            /*
               Draw true RGB pixel.
               Two solid blocks per pixel.
            */

            printf(
                "\033[38;2;%d;%d;%dm██",
                c.r,
                c.g,
                c.b
            );
        }
    }

    /*
       End synchronized frame.
    */

    printf("\033[0m");
    printf("\033[?2026l");

    fflush(stdout);
}


/* ==========================================
   MAIN
   ========================================== */

int main(void)
{
    setlocale(LC_ALL, "");

    initscr();

    noecho();
    cbreak();
    curs_set(0);

    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);

    /*
       Initialize black terminal background.
       Clear only once, not every frame.
    */

    printf("\033[?25l");
    printf("\033[0m");
    printf("\033[48;2;0;0;0m");
    printf("\033[2J\033[H");

    fflush(stdout);

    /*
       Continuous stripe animation phase.
    */

    double stripe_phase = 0.0;

    while (1)
    {
        int ch = getch();

        if (ch == 'q' || ch == 'Q' || ch == 27)
            break;

        /*
           Handle terminal resizing.
        */

        if (ch == KEY_RESIZE)
        {
            printf("\033[0m");
            printf("\033[48;2;0;0;0m");
            printf("\033[2J\033[H");
            fflush(stdout);
        }

        /*
           Render sun.
        */

        draw_sun(stripe_phase);

        /*
           Advance stripes continuously downward.
           Never reverse direction.
        */

        stripe_phase += STRIPE_SPEED;

        stripe_phase = fmod(
            stripe_phase,
            STRIPE_SPACING
        );

        napms(FRAME_DELAY);
    }

    /*
       Restore terminal.
    */

    endwin();

    printf("\033[0m");
    printf("\033[?2026l");
    printf("\033[?25h");
    printf("\033[2J\033[H");

    return 0;
}


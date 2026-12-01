// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * sort.c
 *
 * Written by Adam Bryant as a replacement for 'sort'
 * for use with the conquer program.  Note that it
 * is initially written with this program in mind and
 * will not have many features useful elsewhere.
 *
 * VARIOUS METHODS OF USE:
 *
 *   standard in to standard out:
 *          'cat foo | conqsort > foonew'
 *   file input to standard output:
 *          'conqsort foo > foonew'
 *   file input to file output:
 *          'conqsort foo foonew'
 *
 * OR MAY EVEN OVERWRITE INITIAL FILE VIA:
 *
 *          'conqsort foo foo'
 *
 * Design Notes:
 *   - all of the file will have to be placed into memory;
 *   - to allow for any line length, space will be malloced()
 *      as it comes in.
 *
 * Initial Revision:		(adb@bucsf.bu.edu)
 *     Tuesday March 21th, 1989 - Began the program at 23:26 EST
 *     Wednesday March 22nd, 1989 - Finished the initial version 11:29 EST
 *     Wednesday July 5th, 1989 - Stopped use of sysexits.h 7:22 EST
 *     Friday April 5th, 1991 - Added in some system ULTRIX tests 2:56 PM EST
 *     February, 1992 (adb@csa.bu.edu === bucsf dead) ;-)
 *     Friday April 24th, 1992 - Fixed "repeats" code which was given
 *		another user (who?). 4:25 PM EST
 *     Thursday May 7th, 1992 - Make "1 more times" -> "1 more time".
 *     Saturday October 10th, 1992 - Make sure blank lines aren't messed up.
 *
 */


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* system definitions just in case */
#ifndef FALSE
#define FALSE (0)
#define TRUE  (1)
#endif /* FALSE */

/* system exit definitions from sysexits.h on BSD machines */
#ifndef EX_OK
#define EX_OK             0   /* successful termination */
#define EX_USAGE          64  /* invalid command line format */
#define EX_NOINPUT        66  /* could not open input file */
#define EX_SOFTWARE       70  /* software error; couldn't malloc */
#define EX_CANTCREAT      73  /* could not create output file */
#endif /* EX_OK */

/* number of characters to compare by default */
#define DEFAULT_COMP 2
#define MAX_STR      200

/* structure for holding a line of information */
typedef struct holder {
  char *line;
  struct holder *next;
} L_DATA, *L_PTR;

/* pointer to head of list of lines */
static L_PTR head;

/* usage string */
static const char usage[]="Usage: %s [-num -h] [infile] [outfile]\n\
	-h		display this screen\n\
	-i		treat upper and lower case characters as equivalent\n\
	-num		Sort on first num characters\n";

/* number of characters for comparison */
static int compnum = DEFAULT_COMP;

/* flag for folding upper and lowercase characters */
static int iflag = FALSE;

/* file pointers to infile and outfile */
static FILE *infile, *outfile;

/* macros */
#define UPPER(x) (toupper((unsigned char) (x)))

static int get_line(char data[]);
static void place(const char data[]);
static void send_out(void);
static int comp_line(const char *a, const char *b);
static L_PTR build_node(const char data[], L_PTR nptr);

/* the whole enchaladas */
int
main(int argc, char *argv[])
{
  /* declare temporary variables */
  int i, j, num_args = 0, l, innum = 0,outnum = 0;

  /* input string */
  char data[MAX_STR];

  infile = stdin;
  outfile = stdout;

  /* parse command line arguments */
  for (i = 1; i < argc; i++) {

    /* process non-switch statements */
    if (argv[i][0] != '-') {
      num_args++;
      switch(num_args) {
      case 1:
	/* do not open unless arguments are valid */
	innum = i;
	break;
      case 2:
	/* do not open unless arguments are valid */
	outnum = i;
	break;
      default:
	fprintf(stderr, "%s: Too many parameters\n", argv[0]);
	fprintf(stderr, usage, argv[0]);
	exit(EX_USAGE);
      }
      continue;
    }

    /* process switch statements */
    l = (int) strlen(argv[i]);
    for (j = 1; j < l; j++) {
      switch(argv[i][j]) {
      case 'h':
	fprintf(stderr, usage, argv[0]);
	exit(EX_OK);
      case 'i':
	iflag = TRUE;
	break;
      case '0':
      case '1':
      case '2':
      case '3':
      case '4':
      case '5':
      case '6':
      case '7':
      case '8':
      case '9':
	/* assign new comparison number */
	compnum = 0;
	for(; j < l && argv[i][j] >= '0' && argv[i][j] <= '9'; j++) {
	  if (compnum < MAX_STR) {
	    compnum *= 10;
	    compnum += argv[i][j] - '0';
	  }
	}
	if (compnum > MAX_STR) compnum = MAX_STR;
	j--;
	break;
      default:
	fprintf(stderr, "%s: invalid option '%c' in <%s>\n",
		argv[0], argv[i][j], argv[i]);
	fprintf(stderr, usage, argv[0]);
	exit(EX_USAGE);
      }
    }
  }

  /* open input file now */
  if (innum != 0) {
    if ((infile = fopen(argv[innum], "r")) == (FILE *)NULL) {
      fprintf(stderr, "%s: can't open file <%s> for input\n",
	      argv[0], argv[innum]);
      exit(EX_NOINPUT);
    }
  }

  /* ======= main processing loop ======== */

  while(!feof(infile)) {

    /* remove any lines less than sort characters */
    if (get_line(data) >= compnum) {
      place(data);
    }

  }

  /* ==== end of main processing loop ==== */

  /* close input file if not stdin */
  if (infile != stdin) {
    (void) fclose(infile);
  }

  /* open output file now */
  if(outnum != 0) {
    if ((outfile = fopen(argv[outnum], "w")) == (FILE *)NULL) {
      fprintf(stderr, "%s: cannot open file <%s> for output\n",
	      argv[0], argv[outnum]);
      exit(EX_CANTCREAT);
    }
  }
  send_out();

  /* close output file if not stdout */
  if (outfile != stdout) {
    if (fclose(outfile) != 0) {
      fprintf(stderr, "%s: error writing <%s>\n", argv[0], argv[outnum]);
      exit(EX_CANTCREAT);
    }
  }

  return(EX_OK);
}

/* routine to read all characters in until carriage returns */
static int
get_line(char data[])
{
  int in = 0, ch;

  /* discard exceptionally long lines */
  while ((ch = getc(infile)) != EOF && ch != '\n') {
    /* copy valid input into data */
    if ((in < MAX_STR - 1) &&
	((ch == '\t') || ((ch >= ' ') && (ch <= '~')))) {
      data[in] = (char) ch;
      in++;
    }
  }

  /* end string */
  data[in] = '\0';

  return(in);
}

/* routine to output entire sorted file to outfile */
static void
send_out(void)
{
  L_PTR temp = head, prev;
  int cnt = 0;

  /* nothing was read */
  if (temp == (L_PTR)NULL) return;

  fprintf(outfile, "%s\n", temp->line);
  prev = temp;
  temp = temp->next;

  while (temp != (L_PTR)NULL) {
    if ((strcmp(temp->line, prev->line) == 0) &&
	(prev->line[0] != '5')) {
      cnt++;
    } else if (cnt != 0) {
      fprintf(outfile, "%-*.*s\t\tLast message repeated %d more %s.\n",
	      compnum, compnum, prev->line, cnt,
	      (cnt == 1) ? "time" : "times");
      cnt = 0;
      fprintf(outfile, "%s\n", temp->line);
    } else {
      fprintf(outfile, "%s\n", temp->line);
    }
    prev = temp;
    temp = temp->next;
  }
}

/* routine to sort list as it comes in */
static void
place(const char data[])
{
  L_PTR temp;

  /* find location for placing input */
  if (head == (L_PTR)NULL) {
    /* begin list properly */
    head = build_node(data,(L_PTR)NULL);
  } else if (comp_line(head->line, data) == 1) {
    /* add to beginning of list */
    head = build_node(data,head);
  } else {
    /* otherwise add in proper position */
    temp = head;
    while ((temp->next != (L_PTR)NULL) &&
	   (comp_line(temp->next->line, data) != 1)) {
      temp = temp->next;
    }
    temp->next = build_node(data, temp->next);
  }
}

/* routine to compare two lines through N characters */
/* where N is given by the variable compnum          */
/*    returns:  0 on equal                           */
/*             -1 on a preceding b                   */
/*              1 on a following b                   */
static int
comp_line(const char *a, const char *b)
{
  int i;

  for(i = 0; i < compnum; i++) {
    /* do checks */
    if (iflag) {
      if (UPPER(a[i]) < UPPER(b[i])) return(-1);
      if (UPPER(b[i]) < UPPER(a[i])) return(1);
    } else {
      if (a[i] < b[i]) return(-1);
      if (b[i] < a[i]) return(1);
    }
    if (a[i] == '\0') return(0);
  }
  return(0);
}

/* create L_DATA structure containing a line of data */
/* and the next value set to the given location      */
static L_PTR
build_node(const char data[], L_PTR nptr)
{
  L_PTR temp;

  /* build the memory space */
  if ((temp = (L_PTR)malloc(sizeof(L_DATA))) == (L_PTR)NULL) {
    fprintf(stderr, "Error in creating structure memory!\n");
    exit(EX_SOFTWARE);
  }
  if ((temp->line = strdup(data)) == NULL) {
    fprintf(stderr, "Error in creating data memory!\n");
    exit(EX_SOFTWARE);
  }

  /* assign the values */
  temp->next = nptr;
  return(temp);
}

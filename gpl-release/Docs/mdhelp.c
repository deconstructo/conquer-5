// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Conquer - Classic Multi-Player Strategy Game
 *
 * Copyright (C) 2025 Juan Manuel Méndez Rey <vejeta@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * mdhelp: convert a conquer documentation file written in Markdown
 * into the plain text "help file" format read by the in-game pager.
 *
 * Only the small subset of Markdown used by the documentation is
 * understood (see README.md in this directory):
 *
 *   # Title          chapter title (not shown in the help file)
 *   ## Title         a help page: a line containing only a form feed,
 *                    then the title (highlighted by the pager)
 *   text             paragraph, filled and justified, indented 5
 *   - text           list item: first line indented 5, the rest 10;
 *                    items separated by a blank line get a blank line
 *   "  text"         (after a blank line, within a list) a further
 *                    paragraph of the item, indented 10
 *   text\            (at the end of a line) a line break
 *   ```              start/end of a block shown exactly as written
 *   [text](link)     shown as "[text]"
 *   \c               the punctuation character c
 *
 * usage: mdhelp [infile [outfile]]
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define LINE_LENGTH	70	/* last column of filled text */
#define PARA_INDENT	5	/* indentation of normal paragraphs */
#define ITEM_INDENT	10	/* indentation of list item bodies */
#define MAXLINE		1024	/* longest input line */
#define MAXPARA		16384	/* longest paragraph */

static FILE *out;

/* the paragraph being collected */
static char para[MAXPARA];
static size_t para_len = 0;
static int para_first = PARA_INDENT;	/* indentation of its first line */
static int para_rest = PARA_INDENT;	/* indentation of the other lines */
static int fill_line = 0;		/* alternates the justification */

/* UNESCAPE -- remove the inline markup from a line of text */
static void
unescape(const char *in, char *outbuf, size_t len)
{
  size_t o = 0;
  const char *p = in;

  while ((*p != '\0') && (o + 1 < len)) {
    if ((p[0] == '\\') && (p[1] != '\0') && ispunct((unsigned char) p[1])) {
      outbuf[o++] = p[1];
      p += 2;
    } else if (p[0] == ']' && p[1] == '(') {
      /* [text](link) -> [text] */
      const char *close = strchr(p, ')');
      outbuf[o++] = ']';
      p = (close != NULL) ? close + 1 : p + 1;
    } else {
      outbuf[o++] = *p++;
    }
  }
  outbuf[o] = '\0';
}

/* ADD_TEXT -- append a line of text to the current paragraph */
static void
add_text(const char *text)
{
  char buf[MAXLINE];
  size_t len;

  unescape(text, buf, sizeof(buf));
  len = strlen(buf);
  if (para_len > 0) {
    /* like nroff: two spaces after a sentence ending a line */
    char last = para[para_len - 1];
    size_t back = para_len - 1;

    while ((back > 0) && ((last == '"') || (last == '\'') || (last == ')'))) {
      last = para[--back];
    }
    if (para_len + 2 < sizeof(para)) {
      para[para_len++] = ' ';
      if ((last == '.') || (last == '?') || (last == '!')) {
	para[para_len++] = ' ';
      }
    }
  }
  if (para_len + len >= sizeof(para)) {
    len = sizeof(para) - para_len - 1;
  }
  memcpy(para + para_len, buf, len);
  para_len += len;
  para[para_len] = '\0';
}

/* word list used while filling */
typedef struct {
  const char *start;
  size_t len;
  int gap;	/* spaces wanted before this word */
} WORD;

/* PUT_LINE -- output words [from, to) on one line, justified if asked */
static void
put_line(const WORD *w, int from, int to, int indent, int justify)
{
  int width = indent, gaps = to - from - 1, extra, i, k;

  for (i = from; i < to; i++) {
    width += (int) w[i].len + ((i > from) ? w[i].gap : 0);
  }
  extra = (justify && (gaps > 0)) ? LINE_LENGTH - width : 0;
  if (extra < 0) extra = 0;

  fprintf(out, "%*s", indent, "");
  for (i = from; i < to; i++) {
    if (i > from) {
      int n = w[i].gap, g = i - from - 1;

      /* spread the extra spaces, alternating from the left and right */
      if (extra > 0) {
	int base = extra / gaps, rem = extra % gaps;
	int pos = (fill_line % 2 == 0) ? g : gaps - 1 - g;
	n += base + ((pos < rem) ? 1 : 0);
      }
      for (k = 0; k < n; k++) putc(' ', out);
    }
    fwrite(w[i].start, 1, w[i].len, out);
  }
  putc('\n', out);
  fill_line++;
}

/* FLUSH -- fill and output the current paragraph */
static void
flush_para(void)
{
  static WORD w[MAXPARA / 2];
  int n = 0, i, start, col, indent;
  size_t p = 0;

  if (para_len == 0) return;

  /* split into words, remembering the spacing between them */
  while (p < para_len) {
    int gap = 0;

    while ((p < para_len) && (para[p] == ' ')) {
      gap++;
      p++;
    }
    if (p >= para_len) break;
    w[n].start = para + p;
    w[n].gap = (gap > 2) ? 2 : ((gap == 0) ? 1 : gap);
    while ((p < para_len) && (para[p] != ' ')) p++;
    w[n].len = (size_t) (para + p - w[n].start);
    n++;
  }

  /* fill the lines; justify all but the last one */
  start = 0;
  indent = para_first;
  col = indent;
  for (i = 0; i < n; i++) {
    int need = (int) w[i].len + ((i > start) ? w[i].gap : 0);

    if ((i > start) && (col + need > LINE_LENGTH)) {
      put_line(w, start, i, indent, 1);
      start = i;
      indent = para_rest;
      col = indent + (int) w[i].len;
    } else {
      col += need;
    }
  }
  if (start < n) {
    put_line(w, start, n, indent, 0);
  }

  para_len = 0;
  para[0] = '\0';
}

/* START_PARA -- begin a new paragraph with the given indentation */
static void
start_para(int first, int rest, int blank_before)
{
  flush_para();
  if (blank_before) putc('\n', out);
  para_first = first;
  para_rest = rest;
}

int
main(int argc, char *argv[])
{
  FILE *in = stdin;
  char line[MAXLINE];
  int in_fence = 0, in_list = 0, prev_blank = 1, sections = 0;
  int pending_break = 0;

  out = stdout;
  if ((argc > 1) && ((in = fopen(argv[1], "r")) == NULL)) {
    fprintf(stderr, "%s: cannot open %s\n", argv[0], argv[1]);
    return(1);
  }
  if ((argc > 2) && ((out = fopen(argv[2], "w")) == NULL)) {
    fprintf(stderr, "%s: cannot create %s\n", argv[0], argv[2]);
    return(1);
  }
  if (argc > 3) {
    fprintf(stderr, "usage: %s [infile [outfile]]\n", argv[0]);
    return(1);
  }

  while (fgets(line, sizeof(line), in) != NULL) {
    size_t len = strcspn(line, "\r\n");
    char *text;

    line[len] = '\0';
    while ((len > 0) && (line[len - 1] == ' ')) line[--len] = '\0';

    /* blocks shown exactly as written */
    if (strncmp(line, "```", 3) == 0) {
      flush_para();
      if (!in_fence) putc('\n', out);
      in_fence = !in_fence;
      prev_blank = 0;
      continue;
    }
    if (in_fence) {
      fprintf(out, "%s\n", line);
      continue;
    }

    /* blank lines end paragraphs */
    if (len == 0) {
      flush_para();
      prev_blank = 1;
      pending_break = 0;
      continue;
    }

    /* headings */
    if (strncmp(line, "## ", 3) == 0) {
      char title[MAXLINE];

      flush_para();
      if (sections++ > 0) putc('\n', out);
      unescape(line + 3, title, sizeof(title));
      fprintf(out, "\f\n%s\n", title);
      in_list = 0;
      prev_blank = 1;
      continue;
    }
    if (strncmp(line, "# ", 2) == 0) {
      flush_para();
      in_list = 0;
      prev_blank = 1;
      continue;
    }

    /* list items, their continuations, and plain paragraphs */
    if (strncmp(line, "- ", 2) == 0) {
      start_para(PARA_INDENT, ITEM_INDENT, prev_blank);
      in_list = 1;
      text = line + 2;
    } else if (in_list && (strncmp(line, "  ", 2) == 0)) {
      if (pending_break) {
	start_para(ITEM_INDENT, ITEM_INDENT, 0);
      } else if (prev_blank) {
	start_para(ITEM_INDENT, ITEM_INDENT, 1);
      }
      text = line + 2;
      while (*text == ' ') text++;
    } else {
      if (prev_blank) {
	in_list = 0;
	start_para(PARA_INDENT, PARA_INDENT, 1);
      }
      text = line;
      while (*text == ' ') text++;
    }

    /* a trailing backslash forces a line break */
    len = strlen(text);
    pending_break = 0;
    if ((len > 0) && (text[len - 1] == '\\') &&
	((len < 2) || (text[len - 2] != '\\'))) {
      text[len - 1] = '\0';
      pending_break = 1;
    }
    add_text(text);
    if (pending_break) flush_para();
    prev_blank = 0;
  }
  flush_para();

  if (in != stdin) fclose(in);
  if ((out != stdout) && (fclose(out) != 0)) {
    fprintf(stderr, "%s: error writing output\n", argv[0]);
    return(1);
  }
  return(0);
}

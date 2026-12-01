// SPDX-License-Identifier: GPL-3.0-or-later
/* simple routines to allow read and write a configuration file */
/*
 * Conquer - Classic Multi-Player Strategy Game
 *
 * Originally Copyright (C) 1987-1992 Ed Barlow <barlowedward@hotmail.com>
 * Originally Copyright (C) 1987-1992 Adam Bryant <adb@usa.com>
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
 *
 * Relicensed to GPL v3+ with explicit permission from original authors.
 * For relicensing documentation, see RELICENSING-PERMISSIONS.md
 */
#include "dataX.h"
#include "desigX.h"
#include "elevegX.h"
#include "optionsX.h"

/* ENV_DIRECTORY -- Set a directory from the environment, if permitted
 *
 * The directory overrides are only honoured for the game administrator
 * or when conquer is not running with privileges; a player could
 * otherwise make the privileged program use their own data files and
 * helper programs.
 */
static void
env_directory(char *dir, size_t len, const char *envname, const char *dflt)
{
  const char *val = getenv(envname);

  if ((val != NULL) && (val[0] != '\0') && !priv_trusted()) {
    fprintf(stderr, "%s: ignoring %s for a privileged program\n",
	    prog_name, envname);
    val = NULL;
  }
  if ((val == NULL) || (val[0] == '\0')) {
    val = dflt;
  }
  if (cq_strlcpy(dir, val, len) >= len) {
    fprintf(stderr, "%s: the value of %s is too long\n", prog_name, envname);
    exit(FAIL);
  }
}

/* READ_ENVIRON -- Parse the environment variable used by conquer */
void
read_environ(void)
{
  int i, j, l, val;
  char cq_opts[BIGLTH];

  /* perform identity checking */
  if (user_exists(LOGIN) == FALSE) {
    fprintf(fupdate, "DANGER!!! DANGER!!!!  DANGER, WILL ROBINSON!!!!\n");
    fprintf(fupdate, "MY SENSORS DETECT THAT THERE IS NO GOD!!!!\n\n");
    fprintf(fupdate, "\t===  Please recompile after redefining the  ===\n");
    fprintf(fupdate, "\t=== LOGIN user name in the file \"header.h\". ===\n");
    exit(FAIL);
  }

  /* get user login name */
  if ((get_userid(loginname, sizeof(loginname)) == NULL) ||
      (strlen(loginname) == 0)) {
    fprintf(fupdate, "Cannot get your login name!  Who are you?\n");
    exit(FAIL);
  }

  /* set general environment things */
  datadir[0] = '\0';
  datadirname[0] = '\0';
  defaultdir[0] = '\0';
  helpdir[0] = '\0';
  progdir[0] = '\0';

  /* set the defaults, possibly from the environment */
  env_directory(defaultdir, sizeof(defaultdir), ENVIRON_DFLT, DEFAULTDIR);
  env_directory(helpdir, sizeof(helpdir), ENVIRON_HELP, DEFAULTDIR);
  env_directory(progdir, sizeof(progdir), ENVIRON_EXEC, EXEDIR);

  /* reset parameters */
  cq_opts[0] = '\0';
  val = TRUE;

  /* check environment */
  if (getenv (ENVIRON_OPTS) != NULL) {
    STRCPY(cq_opts, getenv (ENVIRON_OPTS));
  }

  /* parse it */
  if (cq_opts[0] != '\0') {
    l = strlen (cq_opts);
    for (i = 0; i < l; i++) {
      switch (cq_opts[i]) {
      case '!':
	/* negate a setting */
	val = FALSE;
	continue;
      case 'B':
	/* set all blanks */
	conq_allblanks = val;
	break;
      case 'b':
	/* set bottom lines */
	conq_bottomlines = val;
	break;
      case 'E':
      case 'e':
	/* set the system mail check */
	dosysm_check = val;
	break;
      case 'G':
      case 'g':
        /* set gaudy display */
	conq_gaudy = val;
        break;
      case 'H':
      case 'h':
	/* set the header mode */
	conq_mheaders = val;
	break;
      case 'I':
      case 'i':
	conq_infomode = val;
	break;
      case 'T':
      case 't':
	conq_beeper = val;
	break;
      case 'W':
      case 'w':
	/* the water bottoms */
	conq_waterbottoms = val;
	break;
      case 'X':
      case 'x':
	conq_expert = val;
	break;
      case 'N':
      case 'n':
        /* read in the nation name */
        if (strncmp (cq_opts + i + 1, "ation=", 6) == 0) {
          i += 7;
	} else if (strncmp (cq_opts + i + 1, "ationname=", 10) == 0) {
	  i += 11;
	} else if (strncmp (cq_opts + i + 1, "ame=", 4) == 0) {
	  i += 5;
	} else {
	  fprintf (fupdate, "conquer: invalid environment\n");
	  fprintf (fupdate, "\t%s = %s\n", ENVIRON_OPTS, cq_opts);
	  fprintf (fupdate, "\texpected <nation=NAME>\n");
	  exit (FAIL);
	}
        if (i < l) {
          /* grab the nation name */
          for (j = 0; j < l - i && cq_opts[i + j] != ','; j++) {
            if (j < (int) sizeof(nationname) - 1) {
              nationname[j] = cq_opts[i + j];
            }
          }
          nationname[(j < (int) sizeof(nationname)) ?
		     j : (int) sizeof(nationname) - 1] = '\0';
          i += j - 1;
        }
        break;
      case 'D':
      case 'd':
        /* check for data directory */
        if (strncmp (cq_opts + i + 1, "ata=", 4) == 0) {
          i += 5;
        } else if (strncmp (cq_opts + i + 1, "atadir=", 7) == 0) {
	  i += 8;
	} else if (strncmp (cq_opts + i + 1, "irectory=", 9) == 0) {
	  i += 10;
	} else if (strncmp (cq_opts + i + 1, "ir=", 3) == 0) {
	  i += 4;
	} else {
	  fprintf (fupdate, "conquer: invalid environment\n");
	  fprintf (fupdate, "\t%s = %s\n", ENVIRON_OPTS, cq_opts);
	  fprintf (fupdate, "\texpected <data=DIRNAME>\n");
	  exit (FAIL);
	}
        if (i < l) {
          /* grab the data directory */
          for (j = 0; j < l - i && cq_opts[i + j] != ','; j++) {
            datadirname[j] = cq_opts[i + j];
          }
          datadirname[j] = '\0';
          i += j - 1;
        }
        break;
      case ' ':
      case ',':
        /* ignore commas and spaces */
        break;
      default:
        /* complain */
        fprintf (fupdate, "conquer: invalid environment\n");
        fprintf (fupdate, "\t%s = %s\n", ENVIRON_OPTS, cq_opts);
        fprintf (fupdate, "\tunexpected option <%c>\n", cq_opts[i]);
        exit (FAIL);
        break;
      }

      /* now reset the value */
      val = TRUE;
    }
  }
}

/* INIT_DATADIR -- Assign the value of datadir based on datadirname */
void
init_datadir(void)
{
  size_t len;

  /* a player running a privileged conquer may only choose among the
     campaigns kept below the default directory; anything else would
     let them feed their own data files to the privileged program */
  if ((datadirname[0] != '\0') && !priv_trusted() &&
      !cq_name_ok(datadirname, NAMELTH * 3)) {
    fprintf(stderr, "%s: invalid campaign name; campaign names may only\n",
	    prog_name);
    fprintf(stderr, "contain letters, digits, '_' and '-'.\n");
    exit(FAIL);
  }

  if (datadirname[0] != '/') {
    if (strlen (datadirname) > 0) {
      len = (size_t) SPRINTF(datadir, "%s/%s", defaultdir, datadirname);
    } else {
      len = STRCPY(datadir, defaultdir);
      STRCPY(datadirname, "[default]");
    }
  } else {
    len = STRCPY(datadir, datadirname);
  }
  if (len >= sizeof(datadir)) {
    fprintf(stderr, "%s: data directory name is too long\n", prog_name);
    exit(FAIL);
  }
}

/* depth checking */
static int cust_depth = 0;

/* READ_CUSTOM -- This function reads in the list of conquer options */
int
read_custom(char *f_str)
{
  FILE *cust_fp;
  char line[LINELTH + 1];
  char fname[LINELTH];
  int linenum = 0, count, len, value_num;
  const char *home = getenv("HOME");
  size_t plen;

  /* now check the initial value */
  if (STRCPY(fname, f_str) >= sizeof(fname)) {
    return(-1);
  }
  if ((strncmp(fname, "~/", 2) == 0) && (home != NULL)) {
    plen = (size_t) SPRINTF(line, "%s/%s", home, fname + 2);
  } else {
    plen = STRCPY(line, fname);
  }
  if (plen >= sizeof(line)) {
    return(-1);
  }

  /* open the file with the player's own permissions */
  priv_user();
  cust_fp = fopen(line, "r");
  priv_game();
  if (cust_fp == NULL) {
    return(-1);
  }

  /* keep track of depth */
  cust_depth++;
  if (cust_depth >= 10) {
    SPRINTF(string, "Too many include files; aborting %s read", fname);
    errormsg(string);
    fclose(cust_fp);
    cust_depth--;
    return(-1);
  } else if (cust_depth > 5) {
    SPRINTF(string, "Warning: %d deep in include files", cust_depth);
    errormsg(string);
  }

  /* read until complete */
  line[LINELTH] = '\0';
  while (!feof(cust_fp)) {

    /* get it line by line */
    line[0] = '\0';
    if (fgets(line, LINELTH, cust_fp) == NULL) {
      break;
    }
    linenum++;

    /* clean out white space and comments */
    len = trim_str(line, TRUE);

    /* now check for empty lines */
    if (len == 0) continue;

    /* determine truth or falsehood off setting */
    if (line[0] == '!') {
      value_num = FALSE;
      line[0] = ' ';
      len = trim_str(line, TRUE);
    } else {
      value_num = TRUE;
    }

    /* parse the line */
    if (strncmp(line, "include:", 8) == 0) {
      /* recurse */
      trim_str(line + 8, FALSE);
      if (read_custom(line + 8) == -1) {
	SPRINTF(string, "Could not read in the include file <%s>",
		line + 8);
	errormsg(string);
      }
    } else if (strncmp(line, "contour ", 8) == 0) {

      /* get the contour type */
      for (count = 0; count < ELE_NUMBER; count++) {
	len = strlen(ele_info[count].name);
	if (strncmp(line + 8, ele_info[count].name, len) == 0) break;
      }

      /* test validity */
      if (count == ELE_NUMBER) {
	SPRINTF(string, "%s [%d]: unknown contour type",
		fname, linenum);
	errormsg(string);
      } else if (line[len + 8] != '=') {
	SPRINTF(string, "%s [%d]: format \"conquer type=c\" not found",
		fname, linenum);
	errormsg(string);
      } else {
	value_num = line[len + 9];
	if (isdigit(value_num) ||
	    !isprint(value_num) ||
	    (isspace(value_num) &&
	     ((value_num != ' ') ||
	      (count != ELE_WATER)))) {
	  SPRINTF(string, "%s [%d]: invalid symbol value for contour",
		  fname, linenum);
	  errormsg(string);
	} else {
	  /* store it */
	  ele_info[count].symbol = value_num;
	}
      }

    } else if (strncmp(line, "vegetation ", 11) == 0) {

      /* get the contour type */
      for (count = 0; count < VEG_NUMBER; count++) {
	len = strlen(veg_info[count].name);
	if (strncmp(line + 11, veg_info[count].name, len) == 0) break;
      }

      /* test validity */
      if (count == VEG_NUMBER) {

	SPRINTF(string, "%s [%d]: unknown vegetation type",
		fname, linenum);
	errormsg(string);

      } else if (line[len + 11] != '=') {

	SPRINTF(string, "%s [%d]: format \"vegetation type=c\" not found",
		fname, linenum);
	errormsg(string);
	  
      } else {
	value_num = line[len + 12];
	if (isdigit(value_num) ||
	    !isprint(value_num) ||
	    (isspace(value_num) &&
	     ((value_num != ' ') ||
	      (count != VEG_NONE)))) {
	  SPRINTF(string, "%s [%d]: invalid symbol value for vegetation",
		  fname, linenum);
	  errormsg(string);
	} else {
	  /* store it */
	  veg_info[count].symbol = value_num;
	}
      }

    } else if (strncmp(line, "designation ", 12) == 0) {

      /* get the designation type */
      for (count = 0; count < MAJ_NUMBER; count++) {
	len = strlen(maj_dinfo[count].name);
	if (strncmp(line + 12, maj_dinfo[count].name, len) == 0) break;
      }

      /* test validity */
      if (count == MAJ_NUMBER) {
	SPRINTF(string, "%s [%d]: unknown designation type",
		fname, linenum);
	errormsg(string);
      } else if (line[len + 12] != '=') {
	fprintf(fupdate, "%s [%d]: format \"designation type=c\" not found",
		fname, linenum);
	errormsg(string);
      } else {
	value_num = line[len + 13];
	if (isdigit(value_num) || !isprint(value_num) ||
	    isspace(value_num)) {
	  SPRINTF(string, "%s [%d]: invalid symbol value for designation",
		  fname, linenum);
	  errormsg(string);
	} else {
	  /* store it */
	  maj_dinfo[count].symbol = value_num;
	}
      }

    } else if (strncmp(line, "zoom-level:", 11) == 0) {

      /* set the zoom level if found */
      (void) trim_str(line + 11, FALSE);
      for (count = 0; count < ZOOM_NUMBER; count++) {
	if (strcmp(line + 11, zooms[count]) == 0) break;
      }
      if (count == ZOOM_NUMBER) {
	SPRINTF(string, "%s [%d]: unknown zoom specification",
		fname, linenum);
	errormsg(string);
      } else {
	zoom_level = count;
      }

    } else if ((strncmp(line, "nation", 6) == 0) ||
	       (strncmp(line, "nationname", 10) == 0) ||
	       (strncmp(line, "name", 4) == 0)) {

      /* provide the nation settings */
      for (count = 0; count < len; count++) {
	if (line[count] == ':') {
	  count++;
	  break;
	}
      }
      if (count == len) {
	SPRINTF(string, "%s [%d]: could not find ':' delimiter",
		  fname, linenum);
	errormsg(string);
      } else {
	/* now clean up the nation name */
	(void) trim_str(line + count, FALSE);
	STRCPY(nationname, line + count);
      }

    } else if ((strncmp(line, "campaign", 7) == 0) ||
	       (strncmp(line, "data", 4) == 0) ||
	       (strncmp(line, "directory", 8) == 0)) {

      /* now determine the campaign */
      for (count = 0; count < len; count++) {
	if (line[count] == ':') {
	  count++;
	  break;
	}
      }
      if (count == len) {
	SPRINTF(string, "%s [%d]: could not find ':' delimiter",
		fname, linenum);
	errormsg(string);
      } else {
	/* now clean up the directory name */
	(void) trim_str(line + count, FALSE);
	STRCPY(datadirname, line + count);
      }

    } else if (strncmp("display-mode", line, 12) == 0) {
      /* store the display settings */
      (void) trim_str(line + 12, FALSE);
      display_setup(line + 12, fname, linenum);
    } else if (strncmp("default-display", line, 15) == 0) {
      /* store the display settings */
      (void) trim_str(line + 15, FALSE);
      dflt_disp_setup(line + 15, fname, linenum);
    } else {

      /* must be one of the option flags */
      for (count = 0; count < options_number; count++) {
	len = strlen(opt_list[count]);
	if (strncmp(line, opt_list[count], len) == 0) break;
      }
      if (count == options_number) {
	SPRINTF(string, "%s [%d]: unknown configuration command",
		fname, linenum);
	errormsg(string);
      } else {

	/* switch based on the value */
	switch (count) {
	case OPT_BINDKEY:
	case OPT_REBIND:
	case OPT_UNBIND:
	  /* the key binding commands */
	  trim_str(line + len, FALSE);
	  keysys_setup(count, line + len, fname, linenum);
	  break;
	case OPT_INFOMODE:
	  /* information mode active */
	  conq_infomode = value_num;
	  break;
	case OPT_MAILCHECK:
	  /* check the mail spooler */
	  dosysm_check = value_num;
	  break;
	case OPT_ALLBLANKS:
	  /* set the all blank option */
	  conq_allblanks = value_num;
	  break;
	case OPT_BOTTOMLINES:
	  /* set the bottom lines option */
	  conq_bottomlines = value_num;
	  break;
	case OPT_WATER_BTM:
	  /* set the water bottom option */
	  conq_waterbottoms = value_num;
	  break;
	case OPT_TBELL:
	  /* to beep or not to beep! */
	  conq_beeper = value_num;
	  break;
	case OPT_EXPERT:
	  /* good or not good? */
	  conq_expert = value_num;
	  break;
	case OPT_GAUDY:
	  /* highlighting? */
	  conq_gaudy = value_num;
	  break;
	case OPT_SUPPLY:
	  /* supply level */
	  if (sscanf(line + len + 1, "%d", &value_num) == 1) {
	    conq_supply_level = value_num;
	  }
	  break;
	case OPT_PAGETAB:
	  /* check the pager tab setting */
	  if (sscanf(line + len + 1, "%d", &value_num) == 1) {
	    pager_tab = value_num;
	  }
	  break;
	case OPT_PAGESCROLL:
	  /* check the pager scroll */
	  if (sscanf(line + len + 1, "%d", &value_num) == 1) {
	    pager_scroll = value_num;
	  }
	  break;
	case OPT_PAGEOFFSET:
	  /* check the pager offset */
	  if (sscanf(line + len + 1, "%d", &value_num) == 1) {
	    pager_offset = value_num;
	  }
	  break;
	default:
	  /* not a valid option for the configuration */
	  SPRINTF(string, "%s [%d]: unknown or outdated configuration command",
		  fname, linenum);
	  errormsg(string);
	  break;
	}

      }

    }
  }

  /* end of file */
  fclose(cust_fp);
  cust_depth--;
  return(0);
}

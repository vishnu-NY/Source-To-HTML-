
#include <stdio.h>
#include <string.h>
#include "s2html_event.h"
#include<ctype.h>

#define SIZE_OF_SYMBOLS (sizeof(symbols))
#define SIZE_OF_OPERATORS (sizeof(operators))
#define WORD_BUFF_SIZE	100

/********** Internal states and event of parser **********/
typedef enum
{
	PSTATE_IDLE,
	PSTATE_PREPROCESSOR_DIRECTIVE,
	PSTATE_SUB_PREPROCESSOR_MAIN,
	PSTATE_SUB_PREPROCESSOR_RESERVE_KEYWORD,
	PSTATE_SUB_PREPROCESSOR_ASCII_CHAR,
	PSTATE_HEADER_FILE,
	PSTATE_RESERVE_KEYWORD,
	PSTATE_NUMERIC_CONSTANT,
	PSTATE_STRING,
	PSTATE_SINGLE_LINE_COMMENT,
	PSTATE_MULTI_LINE_COMMENT,
	PSTATE_ASCII_CHAR
}pstate_e;

/********** global variables **********/

/* parser state variable */
static pstate_e state = PSTATE_IDLE;

/* sub state is used only in preprocessor state */
static pstate_e state_sub = PSTATE_SUB_PREPROCESSOR_MAIN;

/* event variable to store event and related properties */
static pevent_t pevent_data;
static int event_data_idx=0;

static char word[WORD_BUFF_SIZE];
static int word_idx=0;


static char* res_kwords_data[] = {"const", "volatile", "extern", "auto", "register",
   						   "static", "signed", "unsigned", "short", "long", 
						   "double", "char", "int", "float", "struct", 
						   "union", "enum", "void", "typedef", ""
						  };

static char* res_kwords_non_data[] = {"goto", "return", "continue", "break", 
							   "if", "else", "for", "while", "do", 
							   "switch", "case", "default","sizeof", ""
							  };

static char operators[] = {'/', '+', '*', '-', '%', '=', '<', '>', '~', '&', ',', '!', '^', '|'};
static char symbols[] = {'(', ')', '{', '[', ':', '}', ']', ';', '?', '.'};

/********** state handlers **********/
pevent_t * pstate_idle_handler(FILE *fd, int ch);
pevent_t * pstate_single_line_comment_handler(FILE *fd, int ch);
pevent_t * pstate_multi_line_comment_handler(FILE *fd, int ch);
pevent_t * pstate_numeric_constant_handler(FILE *fd, int ch);
pevent_t * pstate_string_handler(FILE *fd, int ch);
pevent_t * pstate_header_file_handler(FILE *fd, int ch);
pevent_t * pstate_ascii_char_handler(FILE *fd, int ch);
pevent_t * pstate_reserve_keyword_handler(FILE *fd, int ch);
pevent_t * pstate_preprocessor_directive_handler(FILE *fd, int ch);
pevent_t * pstate_sub_preprocessor_main_handler(FILE *fd, int ch);

/********** Utility functions **********/

static int is_symbol(char c);
static int is_operator(char c);

/* function to check if given word is reserved key word */
static int is_delimiter(char ch)
{
	
    return isspace((unsigned char)ch) ||
           is_symbol(ch) ||
           is_operator(ch);
} 


static int is_reserved_keyword(char *word)
{
	int idx = 0;

	/* search for data type reserved keyword */
	while(*res_kwords_data[idx])
	{
		if(strcmp(res_kwords_data[idx++], word) == 0)
			return RES_KEYWORD_DATA;
	}

	idx = 0; // reset index
	/* search for non data type reserved key word */
	while(*res_kwords_non_data[idx])
	{
		if(strcmp(res_kwords_non_data[idx++], word) == 0)
			return RES_KEYWORD_NON_DATA;
	}

	return 0; // word did not match, return false
}

/* function to check symbols */
static int is_symbol(char c)
{
	int idx;
	for(idx = 0; idx < SIZE_OF_SYMBOLS; idx++)
	{
		if(symbols[idx] == c)
			return 1;
	}

	return 0;
}

/* function to check operator */
static int is_operator(char c)
{
	int idx;
	for(idx = 0; idx < SIZE_OF_OPERATORS; idx++)
	{
		if(operators[idx] == c)
			return 1;
	}

	return 0;
}

/* to set parser event */
static void set_parser_event(pstate_e s, pevent_e e)
{
	pevent_data.data[event_data_idx] = '\0';
	pevent_data.length = event_data_idx;
	event_data_idx = 0;
	state = s;
	pevent_data.type = e;
}


/************ Event functions **********/

/* This function parses the source file and generate 
 * event based on parsed characters and string
 */
pevent_t *get_parser_event(FILE *fd)
{
	int ch, pre_ch;
	pevent_t *evptr = NULL;
	/* Read char by char */
	while((ch = fgetc(fd)) != EOF)
	{
#ifdef DEBUG
	//	putchar(ch);
#endif
		switch(state)
		{
			case PSTATE_IDLE :
				if((evptr = pstate_idle_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_SINGLE_LINE_COMMENT :
				if((evptr = pstate_single_line_comment_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_MULTI_LINE_COMMENT :
				if((evptr = pstate_multi_line_comment_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_PREPROCESSOR_DIRECTIVE :
				if((evptr = pstate_preprocessor_directive_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_RESERVE_KEYWORD :
				if((evptr = pstate_reserve_keyword_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_NUMERIC_CONSTANT :
				if((evptr = pstate_numeric_constant_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_STRING :
				if((evptr = pstate_string_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_HEADER_FILE :
				if((evptr = pstate_header_file_handler(fd, ch)) != NULL)
					return evptr;
				break;
			case PSTATE_ASCII_CHAR :
				if((evptr = pstate_ascii_char_handler(fd, ch)) != NULL)
					return evptr;
				break;
			default : 
				printf("unknown state\n");
				state = PSTATE_IDLE;
				break;
		}
	}

	if(event_data_idx != 0) //Before declaring EOF, check if we have any data in buffer, if yes then return that as event
	{
    switch(state)
    {
        case PSTATE_NUMERIC_CONSTANT:
            set_parser_event(PSTATE_IDLE,
                             PEVENT_NUMERIC_CONSTANT);
            break;

        case PSTATE_SINGLE_LINE_COMMENT:
            set_parser_event(PSTATE_IDLE,
                             PEVENT_SINGLE_LINE_COMMENT);
            break;

        case PSTATE_MULTI_LINE_COMMENT:
            set_parser_event(PSTATE_IDLE,
                             PEVENT_MULTI_LINE_COMMENT);
            break;

        case PSTATE_STRING:
            set_parser_event(PSTATE_IDLE, PEVENT_STRING);
            break;

        case PSTATE_ASCII_CHAR:
            set_parser_event(PSTATE_IDLE, PEVENT_ASCII_CHAR);
            break;

        case PSTATE_PREPROCESSOR_DIRECTIVE:
            if(state_sub == PSTATE_SUB_PREPROCESSOR_ASCII_CHAR)
                set_parser_event(PSTATE_IDLE, PEVENT_ASCII_CHAR);
            else
                set_parser_event(PSTATE_IDLE,
                                 PEVENT_PREPROCESSOR_DIRECTIVE);

            state_sub = PSTATE_SUB_PREPROCESSOR_MAIN;
            break;

        default:
            set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
            break;
    }

    return &pevent_data;
}

	/* end of file is reached, move back to idle state and set EOF event */
	set_parser_event(PSTATE_IDLE, PEVENT_EOF);

	return &pevent_data; // return final event
}


/********** IDLE state Handler **********
 * Idle state handler identifies
 ****************************************/

pevent_t * pstate_idle_handler(FILE *fd, int ch)
{
	int pre_ch;
	switch(ch)
	{
		case '\'':
		{
			if (event_data_idx != 0)
			{
				ungetc(ch, fd);

				set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);

				return &pevent_data;
			}

			pevent_data.data[event_data_idx++] = ch;

			state = PSTATE_ASCII_CHAR;

			break;
}

		case '/' :
			pre_ch = ch;
			if((ch = fgetc(fd)) == '*') // multi line comment
			{
				if(event_data_idx) // we have regular exp in buffer first process that
				{
					fseek(fd, -2L, SEEK_CUR); // unget chars
					set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
					return &pevent_data;
				}
				else //	multi line comment begin 
				{
#ifdef DEBUG	
					printf("Multi line comment Begin : /*\n");
#endif
					state = PSTATE_MULTI_LINE_COMMENT;
					pevent_data.data[event_data_idx++] = pre_ch; 
					pevent_data.data[event_data_idx++] = ch;
				}
			}
			else if(ch == '/') // single line comment
			{
				if(event_data_idx) // we have regular exp in buffer first process that
				{
					fseek(fd, -2L, SEEK_CUR); // unget chars
					set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
					return &pevent_data;
				}
				else //	single line comment begin
				{
#ifdef DEBUG	
					printf("Single line comment Begin : //\n");
#endif
					state = PSTATE_SINGLE_LINE_COMMENT;
					pevent_data.data[event_data_idx++] = pre_ch;
					pevent_data.data[event_data_idx++] = ch;
				}
			}
			else
					{
						pevent_data.data[event_data_idx++] = pre_ch;

						if(ch != EOF)
							ungetc(ch, fd);
					}
			break;
		case '#' : //preprocessor directive
			 if(event_data_idx)
			{
				ungetc(ch, fd);
				set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
				return &pevent_data;
			}
			else
			{
				state = PSTATE_PREPROCESSOR_DIRECTIVE;
				state_sub = PSTATE_SUB_PREPROCESSOR_MAIN;
				pevent_data.data[event_data_idx++] = ch;
			}
    break;

		case '\"' : // detect string
			if(event_data_idx) // we have regular exp in buffer first process that
			{
				ungetc(ch, fd); // unget char
				set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
				return &pevent_data;
			}
			else // string begin
			{
				state = PSTATE_STRING;
				pevent_data.data[event_data_idx++] = ch;
			}

			break;

		case '0' ... '9':
			if(event_data_idx)
			{
				ungetc(ch, fd);
				set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
				return &pevent_data;
			}
			else
			{
				pevent_data.data[event_data_idx++] = ch;
				state = PSTATE_NUMERIC_CONSTANT;
			}
		break;
		case 'a' ... 'z' : // could be reserved key word
		case 'A' ... 'Z' :
		case '_' :
			if(event_data_idx) // we have regular exp in buffer first process that
			{
				ungetc(ch, fd); // unget char
				set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
				return &pevent_data;
			}
			else // reserved key word begin
			{
				ungetc(ch, fd); // unget char
				state = PSTATE_RESERVE_KEYWORD;

			}

			break;
		default : // Assuming common text starts by default.

			pevent_data.data[event_data_idx++] = ch;

			break;
	}

	return NULL;
}
pevent_t * pstate_preprocessor_directive_handler(FILE *fd, int ch)
{
	int tch;
	switch(state_sub)
	{
		case PSTATE_SUB_PREPROCESSOR_MAIN :
			return pstate_sub_preprocessor_main_handler(fd, ch);
		case PSTATE_SUB_PREPROCESSOR_RESERVE_KEYWORD :
			return pstate_reserve_keyword_handler(fd, ch);
		case PSTATE_SUB_PREPROCESSOR_ASCII_CHAR :
			return pstate_ascii_char_handler(fd, ch);
		default :
				printf("unknown state\n");
				state = PSTATE_IDLE;
	}

	return NULL;
}
pevent_t * pstate_sub_preprocessor_main_handler(FILE *fd, int ch)
{
	/* write a switch case here to detect several events here
	 * This state is similar to Idle state with slight difference
	 * in state transition.
	 * return event data at the end of event
	 * else return NULL
	 */
	
    switch(ch)
    {
        case '\n':
            pevent_data.data[event_data_idx++] = ch;
            state_sub = PSTATE_SUB_PREPROCESSOR_MAIN;
            set_parser_event(PSTATE_IDLE,
                             PEVENT_PREPROCESSOR_DIRECTIVE);
            return &pevent_data;

        case '<':
        case '"':
            if(event_data_idx != 0)
            {
                ungetc(ch, fd);
                set_parser_event(PSTATE_PREPROCESSOR_DIRECTIVE,
                                 PEVENT_PREPROCESSOR_DIRECTIVE);
                return &pevent_data;
            }

            if(ch == '<')
                pevent_data.property = STD_HEADER_FILE;
            else
            {
                pevent_data.property = USER_HEADER_FILE;
                pevent_data.data[event_data_idx++] = ch;
            }

            state = PSTATE_HEADER_FILE;
            break;

        case '\'':
            if(event_data_idx != 0)
            {
                ungetc(ch, fd);
                set_parser_event(PSTATE_PREPROCESSOR_DIRECTIVE,
                                 PEVENT_PREPROCESSOR_DIRECTIVE);
                return &pevent_data;
            }

            pevent_data.data[event_data_idx++] = ch;
            state_sub = PSTATE_SUB_PREPROCESSOR_ASCII_CHAR;
            break;

        default:
            pevent_data.data[event_data_idx++] = ch;
            break;
    }

    return NULL;
}



pevent_t *pstate_header_file_handler(FILE *fd, int ch)
{
    switch(ch)
    {
        case '>':
            if(pevent_data.property == STD_HEADER_FILE)
            {
                set_parser_event(PSTATE_PREPROCESSOR_DIRECTIVE,
                                 PEVENT_HEADER_FILE);
                return &pevent_data;
            }

            pevent_data.data[event_data_idx++] = ch;
            break;

        case '"':
            pevent_data.data[event_data_idx++] = ch;

            if(pevent_data.property == USER_HEADER_FILE)
            {
                set_parser_event(PSTATE_PREPROCESSOR_DIRECTIVE,
                                 PEVENT_HEADER_FILE);
                return &pevent_data;
            }
            break;

        default:
            pevent_data.data[event_data_idx++] = ch;
            break;
    }

    return NULL;
}


	/* write a switch case here to store words
	 * return event data at the end of event
	 * else return NULL
	 */
	pevent_t *pstate_reserve_keyword_handler(FILE *fd, int ch)
{
    while(ch != EOF &&
          (isalnum((unsigned char)ch) || ch == '_'))
    {
        if(event_data_idx >= PEVENT_DATA_SIZE - 1)
        {
            ungetc(ch, fd);
            set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);
            return &pevent_data;
        }

        pevent_data.data[event_data_idx++] = ch;
        ch = fgetc(fd);
    }

    if(ch != EOF)
        ungetc(ch, fd);

    pevent_data.data[event_data_idx] = '\0';

    pevent_data.property =
        is_reserved_keyword(pevent_data.data);

    if(pevent_data.property != 0)
        set_parser_event(PSTATE_IDLE, PEVENT_RESERVE_KEYWORD);
    else
        set_parser_event(PSTATE_IDLE, PEVENT_REGULAR_EXP);

    return &pevent_data;
}




pevent_t *pstate_numeric_constant_handler(FILE *fd, int ch)
{
    switch(ch)
    {
        case '0' ... '9':
        case '.':
            pevent_data.data[event_data_idx++] = ch;
            break;

        default:
            ungetc(ch, fd);

            set_parser_event(PSTATE_IDLE,
                             PEVENT_NUMERIC_CONSTANT);

            return &pevent_data;
    }

    return NULL;
}
pevent_t *pstate_string_handler(FILE *fd, int ch)
{
    while(ch != '\"' && ch != EOF)
    {
        pevent_data.data[event_data_idx++] = ch;

        if(ch == '\\')
        {
            ch = fgetc(fd);

            if(ch == EOF)
                break;

            pevent_data.data[event_data_idx++] = ch;
        }

        ch = fgetc(fd);
    }

    if(ch == '\"')
    {
        pevent_data.data[event_data_idx++] = ch;
    }

    set_parser_event(PSTATE_IDLE, PEVENT_STRING);

    return &pevent_data;
}

pevent_t * pstate_single_line_comment_handler(FILE *fd, int ch)
{
	int pre_ch;
	switch(ch)
	{
		case '\n' : /* single line comment ends here */
#ifdef DEBUG	
			printf("\nSingle line comment end\n");
#endif
			pre_ch = ch;
			pevent_data.data[event_data_idx++] = ch;
			set_parser_event(PSTATE_IDLE, PEVENT_SINGLE_LINE_COMMENT);
			return &pevent_data;
		default :  // collect single line comment chars
			pevent_data.data[event_data_idx++] = ch;
			break;
	}

	return NULL;
}
pevent_t *pstate_multi_line_comment_handler(FILE *fd, int ch)
{
    switch(ch)
    {
        case '*':
            pevent_data.data[event_data_idx++] = ch;

            ch = fgetc(fd);

            if(ch == '/')
            {
                pevent_data.data[event_data_idx++] = ch;

                set_parser_event(PSTATE_IDLE,
                                 PEVENT_MULTI_LINE_COMMENT);

                return &pevent_data;
            }

            if(ch != EOF)
                ungetc(ch, fd);

            break;

        default:
            pevent_data.data[event_data_idx++] = ch;
            break;
    }

    return NULL;
}
pevent_t *pstate_ascii_char_handler(FILE *fd, int ch)
{
    switch(ch)
    {
        case '\\':
            pevent_data.data[event_data_idx++] = ch;

            ch = fgetc(fd);

            if(ch != EOF)
                pevent_data.data[event_data_idx++] = ch;

            break;

        case '\'':
            pevent_data.data[event_data_idx++] = ch;

            if(state == PSTATE_PREPROCESSOR_DIRECTIVE)
            {
                state_sub = PSTATE_SUB_PREPROCESSOR_MAIN;

                set_parser_event(PSTATE_PREPROCESSOR_DIRECTIVE,
                                 PEVENT_ASCII_CHAR);
            }
            else
            {
                set_parser_event(PSTATE_IDLE, PEVENT_ASCII_CHAR);
            }

            return &pevent_data;

        default:
            pevent_data.data[event_data_idx++] = ch;
            break;
    }

    return NULL;
}
/**** End of file ****/

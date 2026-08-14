#ifndef __YSZINT_PIPE_GLUE_H__
#define __YSZINT_PIPE_GLUE_H__

#include "yszint-pipe.h"

#define YSZINT_TYPE_WINDOWS_PIPE_INPUT_STREAM (yszint_windows_pipe_input_stream_get_type ())
#define YSZINT_TYPE_WINDOWS_PIPE_OUTPUT_STREAM (yszint_windows_pipe_output_stream_get_type ())

G_DECLARE_FINAL_TYPE (YszintWindowsPipeInputStream, yszint_windows_pipe_input_stream, YSZINT, WINDOWS_PIPE_INPUT_STREAM, GInputStream)
G_DECLARE_FINAL_TYPE (YszintWindowsPipeOutputStream, yszint_windows_pipe_output_stream, YSZINT, WINDOWS_PIPE_OUTPUT_STREAM, GOutputStream)

#endif

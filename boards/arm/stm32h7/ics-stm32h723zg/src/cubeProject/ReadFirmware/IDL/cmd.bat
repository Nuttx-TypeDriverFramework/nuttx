EmbedXrpcIdlParser.exe -i C2G_Idl_Common.csx  -g server -l cpp-nano -o XrpcCodeGen\Cpp
EmbedXrpcIdlParser.exe -i C2G_Idl_Common.csx  -g client -l cs -o XrpcCodeGen\Cs

EmbedXrpcIdlParser.exe -i C2G_Idl_App.csx  -g server  -l cpp-nano -o XrpcCodeGen\Cpp
EmbedXrpcIdlParser.exe -i C2G_Idl_App.csx  -g client -l cs -o XrpcCodeGen\Cs

EmbedXrpcIdlParser.exe -i firmwareV12.csx  -g server  -l cpp-nano -o XrpcCodeGen\Cpp
EmbedXrpcIdlParser.exe -i firmwareV12.csx  -g client -l cs -o XrpcCodeGen\Cs

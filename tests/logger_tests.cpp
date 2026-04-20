#include "Logger.h"
#include "LoggerFileControl.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
	struct TestCase
	{
		std::string name;
		std::function<void()> run;
	};

	std::filesystem::path make_temp_dir()
	{
		auto now = std::chrono::steady_clock::now().time_since_epoch().count();
		std::filesystem::path dir = std::filesystem::temp_directory_path() / ( "logger_tests_" + std::to_string( now ) );
		std::filesystem::create_directories( dir );
		return dir;
	}

	std::string read_all( const std::filesystem::path& path )
	{
		std::ifstream input( path,std::ios::binary );
		std::ostringstream buffer{};
		buffer << input.rdbuf();
		return buffer.str();
	}

	void require( bool condition,const char* expression,const char* file,int line )
	{
		if( condition )
		{
			return;
		}

		std::ostringstream message{};
		message << file << ':' << line << " check failed: " << expression;
		throw std::runtime_error( message.str() );
	}

	template<typename T,typename U>
	void require_eq( const T& actual,const U& expected,const char* actual_expr,const char* expected_expr,const char* file,int line )
	{
		if( actual == expected )
		{
			return;
		}

		std::ostringstream message{};
		message << file << ':' << line << " check failed: " << actual_expr << " == " << expected_expr
			<< " (values differ)";
		throw std::runtime_error( message.str() );
	}

	template<typename Exception,typename Callable>
	void require_throws( Callable&& callable,const char* expression,const char* file,int line )
	{
		try
		{
			callable();
		}
		catch( const Exception& )
		{
			return;
		}
		catch( const std::exception& e )
		{
			std::ostringstream message{};
			message << file << ':' << line << " expected " << expression << " to throw requested exception, got: " << e.what();
			throw std::runtime_error( message.str() );
		}

		std::ostringstream message{};
		message << file << ':' << line << " expected " << expression << " to throw";
		throw std::runtime_error( message.str() );
	}

	void cleanup_logger( Logger& logger )
	{
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::SemLog );
		logger.SetDebug( Logger::NivelLog::SEMLOG );
		logger.SetForcaMensagem( false );
		logger.SetForcaGravacao( false );
		logger.SetLogGravado( false );
		logger.SetFilename( std::string{} );
		logger.ResetTimers();
	}
}

#define CHECK(expression) require( static_cast<bool>( expression ),#expression,__FILE__,__LINE__ )
#define CHECK_EQ(actual, expected) require_eq( ( actual ),( expected ),#actual,#expected,__FILE__,__LINE__ )
#define CHECK_THROWS_AS(expression, exception_type) require_throws<exception_type>( [&]() { expression; },#expression,__FILE__,__LINE__ )

namespace
{

	void test_default_state_and_setters()
	{
		Logger logger{};

		CHECK_EQ( logger.GetUsarCor(),true );
		CHECK_EQ( logger.GetForcaGravacao(),false );
		CHECK_EQ( logger.GetLogGravado(),false );
		CHECK_EQ( logger.GetForeground(),false );
		CHECK_EQ( logger.GetForcaMensagem(),false );
		CHECK_EQ( logger.GetTempoLog(),1 );
		CHECK_EQ( logger.GetTamanhoMensagem(),Logger::TamanhoMensagem::Curta );
		CHECK_EQ( logger.GetDebug(),Logger::NivelLog::SEMLOG );
		CHECK_EQ( logger.GetDebugNovo(),Logger::NivelLog::SEMLOG );
		CHECK_EQ( logger.GetConsoleArquivoLog(),Logger::ConsoleArquivoLog::SemLog );

		logger.SetUsarCor( false );
		logger.SetForcaGravacao( true );
		logger.SetLogGravado( true );
		logger.SetForeground( true );
		logger.SetForcaMensagem( true );
		logger.SetTempoLog( 2 );
		logger.SetTamanhoMensagem( Logger::TamanhoMensagem::Longa );
		logger.SetDebug( Logger::NivelLog::DEBUG );
		logger.SetDebugNovo( Logger::NivelLog::INFO );
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::ConsoleLog );
		logger.SetMensagem( "ultima mensagem" );
		logger.SetFilename( "arquivo.log" );
		logger.SetDataTrocaLog( "20260420" );

		CHECK_EQ( logger.GetUsarCor(),false );
		CHECK_EQ( logger.GetForcaGravacao(),true );
		CHECK_EQ( logger.GetLogGravado(),true );
		CHECK_EQ( logger.GetForeground(),true );
		CHECK_EQ( logger.GetForcaMensagem(),true );
		CHECK_EQ( logger.GetTempoLog(),2 );
		CHECK_EQ( logger.GetTamanhoMensagem(),Logger::TamanhoMensagem::Longa );
		CHECK_EQ( logger.GetDebug(),Logger::NivelLog::DEBUG );
		CHECK_EQ( logger.GetDebugNovo(),Logger::NivelLog::INFO );
		CHECK_EQ( logger.GetConsoleArquivoLog(),Logger::ConsoleArquivoLog::ConsoleLog );
		CHECK_EQ( logger.GetMensagem(),std::string( "ultima mensagem" ) );
		CHECK_EQ( logger.GetFilename(),std::string( "arquivo.log" ) );
		CHECK_EQ( logger.GetDataTrocaLog(),std::string( "20260420" ) );

		CHECK_THROWS_AS( logger.SetTempoLog( 0 ),std::out_of_range );
		CHECK_THROWS_AS( logger.SetDebug( static_cast<Logger::NivelLog>( 99 ) ),std::out_of_range );
		CHECK_THROWS_AS( logger.SetTamanhoMensagem( static_cast<Logger::TamanhoMensagem>( -1 ) ),std::out_of_range );
		CHECK_THROWS_AS( logger.SetConsoleArquivoLog( static_cast<Logger::ConsoleArquivoLog>( 99 ) ),std::out_of_range );
	}

	void test_template_converters_validate_values()
	{
		Logger::NivelLogTroca nivel{ Logger::NivelLog::SEMLOG,"-l" };
		nivel = 4;
		CHECK( nivel == Logger::NivelLog::INFO );
		nivel = "5";
		CHECK( nivel == Logger::NivelLog::DEBUG );
		CHECK_THROWS_AS( nivel = 99,std::out_of_range );

		Logger::Converte<int> inteiro{};
		inteiro = "42";
		CHECK_EQ( static_cast<int>( inteiro ),42 );
		CHECK_THROWS_AS( inteiro = "0",std::out_of_range );
		CHECK_THROWS_AS( inteiro = "abc",std::invalid_argument );
	}

	void test_should_log_filters_by_level()
	{
		Logger logger{};

		CHECK_EQ( logger.ShouldLog( Logger::NivelLog::ERRO ),false );

		logger.SetDebug( Logger::NivelLog::INFO );
		CHECK_EQ( logger.ShouldLog( Logger::NivelLog::ERRO ),true );
		CHECK_EQ( logger.ShouldLog( Logger::NivelLog::WARN ),true );
		CHECK_EQ( logger.ShouldLog( Logger::NivelLog::INFO ),true );
		CHECK_EQ( logger.ShouldLog( Logger::NivelLog::DEBUG ),false );

		logger.SetForcaMensagem( true );
		CHECK_EQ( logger.ShouldLog( Logger::NivelLog::DEBUG ),true );

		logger.SetDebug( Logger::NivelLog::SEMLOG );
		CHECK_EQ( logger.ShouldLog( Logger::NivelLog::ERRO ),false );
	}

	void test_writes_short_messages_to_file()
	{
		std::filesystem::path dir = make_temp_dir();
		std::filesystem::path log_path = dir / "short.log";

		{
			Logger logger{};
			logger.SetUsarCor( false );
			logger.SetDebug( Logger::NivelLog::DEBUG );
			logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Log );
			logger.SetFilename( log_path.string() );

			logger.log_message( Logger::NivelLog::INFO,"test.cpp","case",10,"Valor %d",42 );
			logger.log_message( Logger::NivelLog::DEBUG,"test.cpp","case",11,"Debug %s","ativo" );
			logger.log_message( Logger::NivelLog::ERRO,"test.cpp","case",12,"Erro %d",7 );
		}

		std::string content = read_all( log_path );
		CHECK( content.find( "[INFO]" ) != std::string::npos );
		CHECK( content.find( "Valor 42" ) != std::string::npos );
		CHECK( content.find( "[DEBG]" ) != std::string::npos );
		CHECK( content.find( "Debug ativo" ) != std::string::npos );
		CHECK( content.find( "[ERRO]" ) != std::string::npos );
		CHECK( content.find( "\033[" ) == std::string::npos );

		std::filesystem::remove_all( dir );
	}

	void test_filters_messages_before_writing()
	{
		std::filesystem::path dir = make_temp_dir();
		std::filesystem::path log_path = dir / "filtered.log";

		{
			Logger logger{};
			logger.SetUsarCor( false );
			logger.SetDebug( Logger::NivelLog::WARN );
			logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Log );
			logger.SetFilename( log_path.string() );

			logger.log_message( Logger::NivelLog::INFO,"test.cpp","case",20,"Nao deve aparecer" );
			logger.log_message( Logger::NivelLog::WARN,"test.cpp","case",21,"Deve aparecer" );
			logger.log_message( Logger::NivelLog::ERRO,"test.cpp","case",22,"Erro tambem aparece" );
		}

		std::string content = read_all( log_path );
		CHECK( content.find( "Nao deve aparecer" ) == std::string::npos );
		CHECK( content.find( "Deve aparecer" ) != std::string::npos );
		CHECK( content.find( "Erro tambem aparece" ) != std::string::npos );

		std::filesystem::remove_all( dir );
	}

	void test_long_messages_and_no_line_feed_command()
	{
		std::filesystem::path dir = make_temp_dir();
		std::filesystem::path log_path = dir / "long.log";

		{
			Logger logger{};
			logger.SetUsarCor( false );
			logger.SetDebug( Logger::NivelLog::INFO );
			logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Log );
			logger.SetTamanhoMensagem( Logger::TamanhoMensagem::Longa );
			logger.SetFilename( log_path.string() );

			logger.log_message( Logger::NivelLog::INFO,"fonte.cpp","funcao_teste",33,"Mensagem longa" );
			logger.log_message( Logger::NivelLog::INFO,"fonte.cpp","funcao_teste",34,"#SEMLF#","Parte 1 " );
			logger.log_message( Logger::NivelLog::INFO,"fonte.cpp","funcao_teste",35,"Parte 2" );
			logger.log_message( Logger::NivelLog::ERRO,"fonte.cpp","funcao_teste",36,"Flush final" );
		}

		std::string content = read_all( log_path );
		CHECK( content.find( "Mensagem longa" ) != std::string::npos );
		CHECK( content.find( "( fonte.cpp; funcao_teste; 33 )" ) != std::string::npos );
		CHECK( content.find( "Parte 1" ) != std::string::npos );
		CHECK( content.find( "Parte 2" ) != std::string::npos );
		CHECK( content.find( "\033[" ) == std::string::npos );

		std::filesystem::remove_all( dir );
	}

	void test_timer_commands_write_elapsed_time()
	{
		std::filesystem::path dir = make_temp_dir();
		std::filesystem::path log_path = dir / "timer.log";

		{
			Logger logger{};
			logger.SetUsarCor( false );
			logger.SetDebug( Logger::NivelLog::TIMER );
			logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Log );
			logger.SetFilename( log_path.string() );

			logger.log_message( Logger::NivelLog::TIMER,"timer.cpp","case",40,"#TIMERINICIO#","0" );
			std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
			logger.log_message( Logger::NivelLog::TIMER,"timer.cpp","case",41,"#TIMERFIM#","0" );
			logger.log_message( Logger::NivelLog::ERRO,"timer.cpp","case",42,"Flush final" );
		}

		std::string content = read_all( log_path );
		CHECK( content.find( "Tempo Gasto: [0]" ) != std::string::npos );

		std::filesystem::remove_all( dir );
	}

	void test_log_file_override_path()
	{
		std::filesystem::path dir = make_temp_dir();
		std::filesystem::path default_path = dir / "default.log";
		std::filesystem::path override_path = dir / "override.log";

		{
			Logger logger{};
			logger.SetUsarCor( false );
			logger.SetDebug( Logger::NivelLog::INFO );
			logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Log );
			logger.SetFilename( default_path.string() );

			logger.log_message( Logger::NivelLog::INFO,"override.cpp","case",50,override_path.string().c_str(),"Vai para override" );
			logger.log_message( Logger::NivelLog::ERRO,"override.cpp","case",51,override_path.string().c_str(),"Flush override" );
		}

		CHECK( std::filesystem::exists( override_path ) );
		CHECK( !std::filesystem::exists( default_path ) );
		CHECK( read_all( override_path ).find( "Vai para override" ) != std::string::npos );

		std::filesystem::remove_all( dir );
	}

	void test_logger_file_control_writes_and_applies_parameters()
	{
		std::filesystem::path dir = make_temp_dir();
		std::filesystem::path control_path = dir / "logger_control.cfg";

		Logger& logger = Logger::Instancia();
		cleanup_logger( logger );

		LoggerFileControl control( control_path.string() );
		CHECK( control.GravarParametros( static_cast<int>( Logger::NivelLog::DEBUG ),
										 static_cast<int>( Logger::TamanhoMensagem::Longa ),
										 1,
										 static_cast<int>( Logger::ConsoleArquivoLog::Console ),
										 true,
										 false ) );

		std::string before = read_all( control_path );
		CHECK( before.find( "debug=5" ) != std::string::npos );
		CHECK( before.find( "mem_gravado=1" ) != std::string::npos );

		CHECK( control.AplicarParametros() );
		CHECK_EQ( logger.GetDebug(),Logger::NivelLog::DEBUG );
		CHECK_EQ( logger.GetDebugNovo(),Logger::NivelLog::DEBUG );
		CHECK_EQ( logger.GetTamanhoMensagem(),Logger::TamanhoMensagem::Longa );
		CHECK_EQ( logger.GetConsoleArquivoLog(),Logger::ConsoleArquivoLog::Console );
		CHECK_EQ( logger.GetForeground(),true );
		CHECK_EQ( logger.GetLogGravado(),false );

		std::string after = read_all( control_path );
		CHECK( after.find( "mem_gravado=0" ) != std::string::npos );

		cleanup_logger( logger );
		std::filesystem::remove_all( dir );
	}

	void test_logger_file_control_ignores_missing_or_inactive_file()
	{
		std::filesystem::path dir = make_temp_dir();
		std::filesystem::path control_path = dir / "logger_control.cfg";

		LoggerFileControl missing( control_path.string() );
		CHECK_EQ( missing.AplicarParametros(),false );

		{
			std::ofstream output( control_path );
			output << "debug=5\n";
			output << "mem_gravado=0\n";
		}

		CHECK_EQ( missing.AplicarParametros(),false );

		std::filesystem::remove_all( dir );
	}

	std::vector<TestCase> all_tests()
	{
		return {
			{ "default state and setters",test_default_state_and_setters },
			{ "template converters validate values",test_template_converters_validate_values },
			{ "ShouldLog filters by level",test_should_log_filters_by_level },
			{ "writes short messages to file",test_writes_short_messages_to_file },
			{ "filters messages before writing",test_filters_messages_before_writing },
			{ "long messages and no line feed command",test_long_messages_and_no_line_feed_command },
			{ "timer commands write elapsed time",test_timer_commands_write_elapsed_time },
			{ "log file override path",test_log_file_override_path },
			{ "LoggerFileControl writes and applies parameters",test_logger_file_control_writes_and_applies_parameters },
			{ "LoggerFileControl ignores missing or inactive file",test_logger_file_control_ignores_missing_or_inactive_file }
		};
	}
}

int main()
{
	int failed = 0;

	for( const TestCase& test : all_tests() )
	{
		try
		{
			test.run();
			std::cout << "[PASS] " << test.name << '\n';
		}
		catch( const std::exception& e )
		{
			++failed;
			std::cerr << "[FAIL] " << test.name << ": " << e.what() << '\n';
		}
		catch( ... )
		{
			++failed;
			std::cerr << "[FAIL] " << test.name << ": unknown exception\n";
		}
	}

	if( failed != 0 )
	{
		std::cerr << failed << " test(s) failed\n";
		return 1;
	}

	std::cout << "All Logger tests passed\n";
	return 0;
}

#pragma once

#include <cstdarg>
#include <chrono>
#include <cstring>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

/* macros de uso do logger */
#define GET_FILENAME(path) (strrchr(path, '/') ? strrchr(path, '/') + 1 : (strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path))
#define __FILE_NAME11__ GET_FILENAME(__FILE__)
#define LOG(nivelog, ...) if( Logger::Instancia().GetDebug() > Logger::NivelLog::SEMLOG ) Logger::Instancia().log_message(nivelog, __FILE_NAME11__, __func__, __LINE__, __VA_ARGS__)
#define LOG_CATCH(fmt, ...) Logger::Instancia().Trata_Excecoes(__FILE_NAME11__, __func__, __LINE__, fmt, ##__VA_ARGS__)

class Logger
{
	public:
	enum class TamanhoMensagem
	{
		Curta = 0,
		Longa
	};

	enum class NivelLog
	{
		SEMLOG = 0,
		TIMER,
		ERRO,
		WARN,
		INFO,
		DEBUG
	};

	enum class ConsoleArquivoLog
	{
		SemLog = 0,
		Console,
		Log,
		ConsoleLog
	};

	enum class FormatoDataHora
	{
		DataSomente,
		DataHora
	};

	template<typename TEnum,int Tmin,int Tmax>
	class EnumTroca
	{
		public:
		TEnum value{};
		const char* nome_parametro{};

		EnumTroca( TEnum v = static_cast<TEnum>( Tmin ),const char* nome = "enum" ):
			value( v ),
			nome_parametro( nome )
		{
		}

		EnumTroca& operator=( int v )
		{
			if( v < Tmin || v > Tmax )
			{
				throw std::out_of_range( std::string( "Valor invalido para o enum: " ) + nome_parametro + std::to_string( v ) );
			}

			value = static_cast<TEnum>( v );
			return *this;
		}

		EnumTroca& operator=( const char* str )
		{
			int v = std::stoi( str );
			return ( *this = v );
		}

		operator TEnum() const
		{
			return value;
		}

		bool operator>( TEnum rhs ) const
		{
			return static_cast<int>( value ) > static_cast<int>( rhs );
		}

		bool operator==( TEnum rhs ) const
		{
			return value == rhs;
		}

		bool operator!=( TEnum rhs ) const
		{
			return value != rhs;
		}
	};

	template<typename T>
	class Converte
	{
		public:
		T value{};

		Converte() = default;

		template<typename U>
		Converte( const U& origem )
		{
			*this = origem;
		}

		template<typename U>
		Converte& operator=( const U& origem )
		{
			std::stringstream ss{};
			ss << origem;

			T convertido{};
			ss >> convertido;

			if( ss.fail() )
			{
				throw std::invalid_argument( "Conversao invalida." );
			}

			validar_negativo( convertido );

			value = convertido;
			return *this;
		}

		operator T() const
		{
			return value;
		}

		bool operator>( const T& rhs ) const
		{
			return value > rhs;
		}

		private:
		template<typename X = T>
		typename std::enable_if<std::is_arithmetic<X>::value>::type validar_negativo( const X& v )
		{
			if( v <= static_cast<X>( 0 ) )
			{
				throw std::out_of_range( "Valor negativo ou zero nao permitido." );
			}
		}

		template<typename X = T>
		typename std::enable_if<!std::is_arithmetic<X>::value>::type validar_negativo( const X& )
		{
		}
	};

	using TamanhoMensagemTroca = EnumTroca<TamanhoMensagem,static_cast<int>( TamanhoMensagem::Curta ),static_cast<int>( TamanhoMensagem::Longa )>;
	using NivelLogTroca = EnumTroca<NivelLog,static_cast<int>( NivelLog::SEMLOG ),static_cast<int>( NivelLog::DEBUG )>;
	using ConsoleArquivoLogTroca = EnumTroca<ConsoleArquivoLog,static_cast<int>( ConsoleArquivoLog::SemLog ),static_cast<int>( ConsoleArquivoLog::ConsoleLog )>;
	using TimerPoint = std::chrono::steady_clock::time_point;

	Logger();
	~Logger();

	static Logger& Instancia();

	void Trata_Excecoes( const char* filename,const char* function,int line,const char* fmt,... );
	void contatempo();
	void log_message( NivelLog nivel,const char* fonte,const char* funcao,int numlinha,const char* fmt,... );
	std::string GetDateTime( FormatoDataHora formato ) const;

	void SetUsarCor( bool valor );
	bool GetUsarCor() const;

	void SetForcaGravacao( bool valor );
	bool GetForcaGravacao() const;

	void SetLogGravado( bool valor );
	bool GetLogGravado() const;

	void SetForeground( bool valor );
	bool GetForeground() const;

	void SetForcaMensagem( bool valor );
	bool GetForcaMensagem() const;

	void SetMensagem( const std::string& valor );
	const std::string& GetMensagem() const;

	void SetFilename( const std::string& valor );
	const std::string& GetFilename() const;

	void SetTempoLog( int valor );
	int GetTempoLog() const;

	void SetDataTrocaLog( const std::string& valor );
	const std::string& GetDataTrocaLog() const;

	void SetTamanhoMensagem( TamanhoMensagem valor );
	TamanhoMensagem GetTamanhoMensagem() const;

	void SetDebug( NivelLog valor );
	NivelLog GetDebug() const;

	void SetDebugNovo( NivelLog valor );
	NivelLog GetDebugNovo() const;

	void SetConsoleArquivoLog( ConsoleArquivoLog valor );
	ConsoleArquivoLog GetConsoleArquivoLog() const;

	void ResetTimers();

	private:
	void log_message_base( NivelLog nivel,const char* fonte,const char* funcao,int numlinha,const char* filename,const char* fmt,va_list args );
	const char* nivel_string( NivelLog nivel ) const;
	const char* nivel_cor( NivelLog nivel ) const;

	bool _usar_cor;
	bool _forca_gravacao;
	bool _log_gravado;
	bool _foreground;
	bool _forca_mensagem;
	bool _semlf;
	bool _timerfim;
	bool _completa;

	std::string _mensagem;
	std::string _filename;
	Converte<int> _tempo_log;
	std::string _datatrocaLog;

	TamanhoMensagemTroca _tamanho_mensagem;
	NivelLogTroca _debug;
	NivelLogTroca _debug_novo;
	ConsoleArquivoLogTroca _console_arquivo_LOG;

	std::vector<TimerPoint> _inicio;
	std::mutex _logger_mutex;
	std::once_flag _locale_once;
	std::once_flag _gravacao_once;
};
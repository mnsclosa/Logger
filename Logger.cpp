/*
 *  Esta classe foi utilizada ao longo da minha carreira em diferentes empresas,
 *  servindo como uma ferramenta essencial para diagnóstico e suporte em momentos críticos.
 *
 *  A classe Logger foi criada com o objetivo de monitorar aplicações em produção,
 *  principalmente em cenários onde a reprodução do erro não é simples ou imediata.
 *
 *  Uma das principais vantagens é a capacidade de se autoativar: caso ocorra uma exceção
 *  e o log não esteja habilitado, o sistema automaticamente ativa o log em nível máximo
 *  por um período de tempo configurável, permitindo capturar o contexto completo do problema
 *  sem necessidade de reiniciar a aplicação.
 *
 *  Foi implementado também um mecanismo de medição de tempo (Timer), baseado em pares
 *  de marcação (início/fim), permitindo identificar pontos de lentidão e gargalos
 *  de performance com precisão.
 *
 *  A classe foi projetada para funcionar tanto em Windows quanto em Linux, mantendo
 *  praticamente total compatibilidade. Devido a diferencas entre implementacoes da STL,
 *  foi necessario utilizar um unico bloco condicional (#ifdef) para garantir
 *  compatibilidade entre compiladores.
 *
 *  Outro ponto importante é a possibilidade de alterar o comportamento do logger
 *  em tempo de execução, sem necessidade de reiniciar a aplicação. Isso é feito
 *  através de um arquivo de configuração (CFG), permitindo ajustar níveis de log,
 *  formato de mensagens e destino de saída dinamicamente.
 *
 *  Caso nenhum nome seja especificado, tanto o arquivo de log quanto o arquivo
 *  de configuração assumem nomes padrão e são criados no mesmo diretório do executável.
 *
 *  Além disso, o logger possui controle automático de rotação de arquivos,
 *  criando um novo arquivo a cada virada de dia (meia-noite), preservando
 *  o histórico com identificação por data.
 *
 *  A implementação também considera cenários multithread, garantindo
 *  sincronização segura através de mutex, evitando corrupção de dados
 *  e mantendo a integridade das mensagens de log.
 *
 *  O objetivo principal desta classe é fornecer um mecanismo leve, robusto
 *  e de baixo impacto em performance, adequado para sistemas críticos,
 *  aplicações financeiras e ambientes de alta concorrência.
 */

 /*
  *  Funcionamento do log:
  *
  *  1)  Modo básico:
  *      -tm0: Mensagem curta (ideal para produção)
  *      -tm1: Mensagem longa (inclui fonte, função e linha para suporte)
  *
  *  2)  Níveis de log:
  *      -l0: Sem log
  *      -l1: ERRO
  *      -l2: WARN
  *      -l3: INFO
  *      -l4: Todos os anteriores + DEBUG
  *
  *  3)  Log temporário:
  *      -tlX: Define o tempo (em minutos) para gravação automática de log
  *            em modo forçado após exceções.
  *
  *  4)  Destino do log (-ca):
  *      Console       -> exibe apenas na tela
  *      Log           -> grava apenas em arquivo
  *      ConsoleLog    -> exibe e grava simultaneamente
  *
  *  5)  Autoativação em caso de erro:
  *      Se ocorrer uma exceção e o log estiver desabilitado,
  *      o sistema ativa automaticamente o log em nível INFO/DEBUG
  *      por um período determinado, registrando o máximo de informações
  *      possíveis para análise posterior.
  *
  *  6)  Timer:
  *      #TIMERINICIO# -> marca início
  *      #TIMERFIM#    -> calcula e registra o tempo decorrido
  *
  *  7)  Mensagens especiais:
  *      #SEMLF#       -> permite concatenar mensagens sem quebra de linha
  *
  *  8)  Rotação de log:
  *      A cada mudança de data (meia-noite), o arquivo atual é renomeado
  *      automaticamente e um novo arquivo é iniciado.
  *
  *  9)  Configuração dinâmica:
  *      Parâmetros podem ser alterados via arquivo CFG durante a execução,
  *      sem necessidade de reiniciar a aplicação.
  */

#include "Logger.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>

namespace
{
	int stringToIntSafe( const std::string& valor )
	{
		if( valor.empty() )
		{
			return 0;
		}

		try
		{
			return std::stoi( valor );
		} catch( ... )
		{
			return 0;
		}
	}

	std::string format_variadic_message( const char* fmt,va_list args )
	{
		if( fmt == nullptr )
		{
			return std::string{};
		}

		va_list args_copy{};
		va_copy( args_copy,args );
		int tamanho = std::vsnprintf( nullptr,0,fmt,args_copy );
		va_end( args_copy );

		if( tamanho <= 0 )
		{
			return std::string{};
		}

		std::string buffer( static_cast<std::size_t>( tamanho ) + 1,'\0' );
		std::vsnprintf( &buffer[0],static_cast<std::size_t>( tamanho ) + 1,fmt,args );
		buffer.resize( static_cast<std::size_t>( tamanho ) );

		return buffer;
	}

	int validar_enum_int( int valor,int minimo,int maximo,const char* nome )
	{
		if( valor < minimo || valor > maximo )
		{
			throw std::out_of_range( std::string( "Valor invalido para o enum: " ) + nome + std::to_string( valor ) );
		}

		return valor;
	}

	int validar_positivo( int valor )
	{
		if( valor <= 0 )
		{
			throw std::out_of_range( "Valor negativo ou zero nao permitido." );
		}

		return valor;
	}
}

/// <summary>
/// Construtor basico.
/// </summary>
Logger::Logger():
	_usar_cor( true ),
	_forca_gravacao( false ),
	_log_gravado( false ),
	_gravacao_temporaria_ativa( false ),
	_foreground( false ),
	_forca_mensagem( false ),
	_completa( true ),
	_mensagem(),
	_filename(),
	_logfile(),
	_logfile_path(),
	_tempo_log( 1 ),
	_datatrocaLog(),
	_tamanho_mensagem( static_cast<int>( TamanhoMensagem::Curta ) ),
	_debug( static_cast<int>( NivelLog::SEMLOG ) ),
	_debug_novo( static_cast<int>( NivelLog::SEMLOG ) ),
	_console_arquivo_LOG( static_cast<int>( ConsoleArquivoLog::SemLog ) ),
	_inicio(),
	_logger_mutex(),
	_timer_thread_mutex(),
	_timer_cv(),
	_gravacao_thread(),
	_locale_once(),
	_gravacao_once()
{
}

/// <summary>
/// Destrutor basico.
/// </summary>
Logger::~Logger()
{
	if( _gravacao_temporaria_ativa.load( std::memory_order_relaxed ) == true )
	{
		AguardarTerminoGravacao();
	}
	else
	{
		std::unique_lock<std::mutex> lock( _timer_thread_mutex );
		if( _gravacao_thread.joinable() )
		{
			_gravacao_thread.request_stop();
			lock.unlock();
			_timer_cv.notify_all();
			_gravacao_thread.join();
		}
	}

	std::lock_guard<std::mutex> lock( _logger_mutex );
	CloseLogFile();
}

/// <summary>
/// Retorna a instancia central do logger.
/// </summary>
/// <returns>Referencia para a instancia unica utilizada pelas macros.</returns>
Logger& Logger::Instancia()
{
	static Logger instancia{};
	return instancia;
}

/// <summary>
/// Cuida de todas as excecoes ja tratando o logger.
/// </summary>
/// <param name="filename">Nome do fonte C/C++ que gerou o erro.</param>
/// <param name="function">Nome da funcao que originou o erro.</param>
/// <param name="line">Numero da linha dentro do fonte que contem o erro.</param>
/// <param name="fmt">Texto auxiliar do erro.</param>
/// <param name="...">Parametros adicionais.</param>
void Logger::Trata_Excecoes( const char* filename,const char* function,int line,const char* fmt,... )
{
	try
	{
		throw;
	} catch( const std::runtime_error& e )
	{
		if( _debug.load( std::memory_order_relaxed ) == static_cast<int>( Logger::NivelLog::SEMLOG ) &&
			_forca_gravacao.load( std::memory_order_relaxed ) == false &&
			_log_gravado.load( std::memory_order_relaxed ) == false )
		{
			_console_arquivo_LOG.store( static_cast<int>( ConsoleArquivoLog::Log ),std::memory_order_relaxed );
			_debug.store( static_cast<int>( NivelLog::INFO ),std::memory_order_relaxed );
			_forca_gravacao.store( true,std::memory_order_relaxed );
		}

		log_message( Logger::NivelLog::ERRO,filename,function,line,"%s",e.what() );
	} catch( const std::exception& e )
	{
		if( _debug.load( std::memory_order_relaxed ) == static_cast<int>( Logger::NivelLog::SEMLOG ) &&
			_forca_gravacao.load( std::memory_order_relaxed ) == false &&
			_log_gravado.load( std::memory_order_relaxed ) == false )
		{
			_console_arquivo_LOG.store( static_cast<int>( ConsoleArquivoLog::Log ),std::memory_order_relaxed );
			_debug.store( static_cast<int>( NivelLog::INFO ),std::memory_order_relaxed );
			_forca_gravacao.store( true,std::memory_order_relaxed );
		}

		log_message( Logger::NivelLog::ERRO,filename,function,line,"%s",e.what() );
	} catch( ... )
	{
		if( _debug.load( std::memory_order_relaxed ) == static_cast<int>( Logger::NivelLog::SEMLOG ) &&
			_forca_gravacao.load( std::memory_order_relaxed ) == false &&
			_log_gravado.load( std::memory_order_relaxed ) == false )
		{
			_console_arquivo_LOG.store( static_cast<int>( ConsoleArquivoLog::Log ),std::memory_order_relaxed );
			_debug.store( static_cast<int>( NivelLog::INFO ),std::memory_order_relaxed );
			_forca_gravacao.store( true,std::memory_order_relaxed );
		}

		log_message( Logger::NivelLog::ERRO,filename,function,line,"%s",fmt == nullptr ? "Erro desconhecido capturado." : fmt );
	}
}

/// <summary>
/// Le a data e a hora no instante da gravacao do registro de log.
/// </summary>
/// <param name="formato">Formato desejado da data.</param>
/// <returns>String formatada com data ou data e hora.</returns>
std::string Logger::GetDateTime( FormatoDataHora formato ) const
{
	std::time_t t = std::time( nullptr );
	std::tm tempo{};

#ifdef _WIN32
	localtime_s( &tempo,&t );
#else
	localtime_r( &t,&tempo );
#endif

	char buffer[64]{};

	if( formato == FormatoDataHora::DataSomente )
	{
		std::snprintf( buffer,sizeof( buffer ),"%04d%02d%02d",
					   tempo.tm_year + 1900,
					   tempo.tm_mon + 1,
					   tempo.tm_mday );
	}
	else
	{
		std::snprintf( buffer,sizeof( buffer ),"%04d%02d%02d-%02d%02d%02d",
					   tempo.tm_year + 1900,
					   tempo.tm_mon + 1,
					   tempo.tm_mday,
					   tempo.tm_hour,
					   tempo.tm_min,
					   tempo.tm_sec );
	}

	return std::string( buffer );
}

/// <summary>
/// Aguarda o tempo configurado e encerra a gravacao forcada.
/// </summary>
void Logger::contatempo()
{
	contatempo( std::stop_token{} );
}

void Logger::contatempo( std::stop_token stop_token )
{
	int tempo_log = 1;
	tempo_log = _tempo_log.load( std::memory_order_relaxed );

	std::unique_lock<std::mutex> lock( _timer_thread_mutex );
	bool cancelado = _timer_cv.wait_for( lock,std::chrono::minutes( tempo_log ),[&stop_token]()
	{
		return stop_token.stop_requested();
	} );
	lock.unlock();

	if( cancelado )
	{
		_gravacao_temporaria_ativa.store( false,std::memory_order_relaxed );
		return;
	}

	LOG( Logger::NivelLog::INFO,"--------------------------------------------------------- Termino da Gravacao ---------------------------------------------------------" );

	_debug.store( _debug_novo.load( std::memory_order_relaxed ),std::memory_order_relaxed );
	_log_gravado.store( true,std::memory_order_relaxed );
	_gravacao_temporaria_ativa.store( false,std::memory_order_relaxed );
}

void Logger::StartTemporaryRecordingTimer()
{
	std::unique_lock<std::mutex> lock( _timer_thread_mutex );
	if( _gravacao_thread.joinable() )
	{
		_gravacao_temporaria_ativa.store( false,std::memory_order_relaxed );
		_gravacao_thread.request_stop();
		_timer_cv.notify_all();
		lock.unlock();
		_gravacao_thread.join();
		lock.lock();
	}

	_gravacao_temporaria_ativa.store( true,std::memory_order_relaxed );
	_gravacao_thread = std::jthread( [this]( std::stop_token stop_token )
	{
		this->contatempo( stop_token );
	} );
}

bool Logger::EnsureLogFileOpen( const std::string& filename )
{
	if( _logfile.is_open() && _logfile_path == filename )
	{
		return true;
	}

	CloseLogFile();

	_logfile.open( filename,std::ios::app );
	if( !_logfile.is_open() )
	{
		_logfile_path.clear();
		return false;
	}

	_logfile_path = filename;
	return true;
}

void Logger::CloseLogFile()
{
	if( _logfile.is_open() )
	{
		_logfile.flush();
		_logfile.close();
	}

	_logfile_path.clear();
}

void Logger::AguardarTerminoGravacao()
{
	if( _gravacao_temporaria_ativa.load( std::memory_order_relaxed ) == false )
	{
		return;
	}

	std::unique_lock<std::mutex> lock( _timer_thread_mutex );
	if( _gravacao_thread.joinable() == false )
	{
		return;
	}

	lock.unlock();
	_gravacao_thread.join();
}

/// <summary>
/// Recebe os parametros variadicos e trata comandos especiais do logger.
/// </summary>
/// <param name="nivel">Nivel do log.</param>
/// <param name="fonte">Nome do fonte.</param>
/// <param name="funcao">Nome da funcao.</param>
/// <param name="numlinha">Numero da linha.</param>
/// <param name="fmt">Formato da mensagem ou comando especial.</param>
/// <param name="...">Parametros variadicos.</param>
void Logger::log_message( NivelLog nivel,const char* fonte,const char* funcao,int numlinha,const char* fmt,... )
{
	va_list args{};
	va_start( args,fmt );

	const char* filename_override = nullptr;
	const char* final_fmt = fmt;
	bool semlf = false;
	bool timerfim = false;

	if( fmt != nullptr && fmt[0] == '/' && fmt[1] != '\0' )
	{
		filename_override = fmt;
		final_fmt = va_arg( args,const char* );
	}
	else if( fmt != nullptr && fmt[0] != '\0' && std::strchr( fmt,':' ) != nullptr )
	{
		const char* barra = std::strchr( fmt,'\\' );
		const char* barra2 = std::strchr( fmt,'/' );

		if( ( barra != nullptr || barra2 != nullptr ) && fmt[1] == ':' )
		{
			filename_override = fmt;
			final_fmt = va_arg( args,const char* );
		}
	}
	else if( fmt != nullptr && fmt[0] == '#' )
	{
		if( std::strcmp( fmt,"#SEMLF#" ) == 0 )
		{
			semlf = true;
			final_fmt = va_arg( args,const char* );
		}
		else if( std::strcmp( fmt,"#TIMERINICIO#" ) == 0 )
		{
			const char* numero_str = va_arg( args,const char* );
			int numero = 0;

			if( numero_str != nullptr )
			{
				numero = std::atoi( numero_str );
			}

			++numero;

			if( numero > 0 )
			{
				std::size_t indice = static_cast<std::size_t>( numero - 1 );
				std::lock_guard<std::mutex> lock( _logger_mutex );
				if( _inicio.size() <= indice )
				{
					_inicio.resize( static_cast<std::size_t>( numero ) );
				}

				_inicio[indice] = std::chrono::steady_clock::now();
			}

			va_end( args );
			return;
		}
		else if( std::strcmp( fmt,"#TIMERFIM#" ) == 0 )
		{
			timerfim = true;
			final_fmt = va_arg( args,const char* );
		}
	}

	log_message_base( nivel,fonte,funcao,numlinha,filename_override,final_fmt,args,semlf,timerfim );
	va_end( args );
}

/// <summary>
/// Realiza a gravacao efetiva do log em console e/ou arquivo.
/// </summary>
/// <param name="nivel">Nivel do log.</param>
/// <param name="fonte">Nome do fonte.</param>
/// <param name="funcao">Nome da funcao.</param>
/// <param name="numlinha">Numero da linha.</param>
/// <param name="filename_override">Arquivo alternativo de destino.</param>
/// <param name="fmt">Formato da mensagem.</param>
/// <param name="args">Lista de argumentos variadicos.</param>
/// <summary>
void Logger::log_message_base( NivelLog nivel,const char* fonte,const char* funcao,int numlinha,const char* filename_override,const char* fmt,va_list args,bool semlf,bool timerfim )
{
	const int nivel_int = static_cast<int>( nivel );
	const int debug = _debug.load( std::memory_order_relaxed );
	const bool forca_mensagem = _forca_mensagem.load( std::memory_order_relaxed );

	if( nivel_int > debug && forca_mensagem == false )
	{
		return;
	}

	const bool usar_cor = _usar_cor.load( std::memory_order_relaxed );
	const int tamanho_mensagem = _tamanho_mensagem.load( std::memory_order_relaxed );
	const int destino_log = _console_arquivo_LOG.load( std::memory_order_relaxed );
	const int tempo_log = _tempo_log.load( std::memory_order_relaxed );

	std::string tempo = GetDateTime( FormatoDataHora::DataHora );
	const char* fonte_ok = ( fonte != nullptr ? fonte : "" );
	const char* funcao_ok = ( funcao != nullptr ? funcao : "" );
	std::string mensagem_formatada{};
	int numero_timer = 0;

	if( timerfim == false )
	{
		mensagem_formatada = format_variadic_message( fmt,args );
	}
	else
	{
		std::string numero_str = format_variadic_message( fmt,args );
		if( !numero_str.empty() )
		{
			numero_timer = std::atoi( numero_str.c_str() );
		}
	}

	std::unique_lock<std::mutex> lock( _logger_mutex );
	bool iniciar_timer_gravacao = false;

	if( timerfim == true )
	{
		std::ostringstream oss{};

		if( numero_timer >= 0 && static_cast<std::size_t>( numero_timer ) < _inicio.size() )
		{
			std::chrono::steady_clock::time_point fim = std::chrono::steady_clock::now();
			std::chrono::microseconds delta = std::chrono::duration_cast<std::chrono::microseconds>( fim - _inicio[static_cast<std::size_t>( numero_timer )] );

			long long total_micro = delta.count();
			long long segundos = total_micro / 1000000LL;
			long long microssegundos = total_micro % 1000000LL;

			oss << "Tempo Gasto: [" << numero_timer << "] " << segundos << ',' << std::setw( 6 ) << std::setfill( '0' ) << microssegundos << "s";
		}
		else
		{
			oss << "Tempo Gasto: [" << numero_timer << "] ( NAO EXISTE UM VALOR INICIAL PARA ESTE TIMER. )";
		}

		mensagem_formatada = oss.str();
	}

	_mensagem = mensagem_formatada;

	std::string msg_tmp = mensagem_formatada;
	msg_tmp.erase( std::remove_if( msg_tmp.begin(),msg_tmp.end(),[]( char c )
	{
		return c == '\r' || c == '\n';
	} ),msg_tmp.end() );

	const char* nivelStr = nivel_string( nivel );
	const char* cor = usar_cor ? nivel_cor( nivel ) : "";
	const char* corTM1 = usar_cor ? "\033[1;35m" : "";
	const char* reset = usar_cor ? "\033[0m" : "";

	std::string message_final{};
	if( _completa == true )
	{
		message_final = tempo + " - " + cor + "[" + nivelStr + "] " + reset + msg_tmp +
			( ( tamanho_mensagem == static_cast<int>( Logger::TamanhoMensagem::Longa ) ) ?
			  std::string( corTM1 ) + " ( " + std::string( fonte_ok ) + "; " + std::string( funcao_ok ) + "; " + std::to_string( numlinha ) + " )"
			  : "" ) + reset + ( semlf == false ? "\n" : "" );

		if( semlf == true )
		{
			_completa = false;
		}
	}
	else
	{
		message_final = msg_tmp + ( semlf == false ? "\n" : "" );

		if( semlf == false )
		{
			_completa = true;
		}
	}

	std::replace( message_final.begin(),message_final.end(),'\x01','!' );

	std::string arquivo_final{};
	if( filename_override != nullptr && filename_override[0] != '\0' )
	{
		arquivo_final = filename_override;
	}
	else if( !_filename.empty() )
	{
		arquivo_final = _filename;
	}
	else
	{
		arquivo_final = "log_tmp.log";
	}

	switch( static_cast<Logger::ConsoleArquivoLog>( destino_log ) )
	{
		case Logger::ConsoleArquivoLog::Log:
		case Logger::ConsoleArquivoLog::ConsoleLog:
		{
			if( !arquivo_final.empty() )
			{
				if( _datatrocaLog.empty() )
				{
					_datatrocaLog = GetDateTime( Logger::FormatoDataHora::DataSomente );
				}

				std::string data_atual = GetDateTime( Logger::FormatoDataHora::DataSomente );

				if( stringToIntSafe( data_atual ) > stringToIntSafe( _datatrocaLog ) )
				{
					std::filesystem::path caminho( arquivo_final );
					if( std::filesystem::exists( caminho ) )
					{
						if( _logfile_path == arquivo_final )
						{
							CloseLogFile();
						}

						std::filesystem::path novo_nome = caminho;
						std::string stem = caminho.stem().string();
						std::string ext = caminho.extension().string();

						if( ext.empty() )
						{
							ext = ".log";
						}

						novo_nome = caminho.parent_path() / ( stem + "-" + _datatrocaLog + ext );

						try
						{
							std::filesystem::rename( caminho,novo_nome );
						} catch( ... )
						{
						}
					}

					_datatrocaLog = data_atual;
				}

				if( !EnsureLogFileOpen( arquivo_final ) )
				{
					std::fprintf( stdout,"%s - Nao foi possivel abrir o arquivo: %s\n",tempo.c_str(),arquivo_final.c_str() );
					std::fflush( stdout );
					return;
				}

				if( tempo_log > 0 && _forca_gravacao.load( std::memory_order_relaxed ) == true && _log_gravado.load( std::memory_order_relaxed ) == false )
				{
					_forca_gravacao.store( false,std::memory_order_relaxed );

					message_final = tempo + " - " + cor + "[" + nivelStr + "] " + reset +
						" ----------------------------------------------------------Inicio da Gravacao----------------------------------------------------------" +
						( ( tamanho_mensagem == static_cast<int>( Logger::TamanhoMensagem::Longa ) ) ?
						  std::string( corTM1 ) + " ( " + std::string( fonte_ok ) + "; " + std::string( funcao_ok ) + "; " + std::to_string( numlinha ) + " )"
						  : "" ) + reset + "\n";

					_logfile << message_final;
					_logfile.flush();

					iniciar_timer_gravacao = true;
				}
				else
				{
					_logfile << message_final;
					if( nivel == Logger::NivelLog::ERRO )
					{
						_logfile.flush();
					}
				}
			}

			if( destino_log == static_cast<int>( Logger::ConsoleArquivoLog::Log ) )
			{
				break;
			}
		}
		[[fallthrough]];
		case Logger::ConsoleArquivoLog::Console:
		{
			std::fprintf( stdout,"%s",message_final.c_str() );
			if( nivel == Logger::NivelLog::ERRO || semlf == true )
			{
				std::fflush( stdout );
			}
		}
		break;

		default:
		break;
	}

	lock.unlock();

	if( iniciar_timer_gravacao )
	{
		StartTemporaryRecordingTimer();
	}
}
/// <summary>
/// Retorna a sigla textual do nivel de log.
/// </summary>
/// <param name="nivel">Nivel do log.</param>
/// <returns>Texto curto do nivel.</returns>
const char* Logger::nivel_string( NivelLog nivel ) const
{
	switch( nivel )
	{
		case Logger::NivelLog::TIMER:
		return "TIMR";
		case Logger::NivelLog::ERRO:
		return "ERRO";
		case Logger::NivelLog::WARN:
		return "WARN";
		case Logger::NivelLog::INFO:
		return "INFO";
		case Logger::NivelLog::DEBUG:
		return "DEBG";
		default:
		return " - ";
	}
}

/// <summary>
/// Retorna a cor ANSI correspondente ao nivel de log.
/// </summary>
/// <param name="nivel">Nivel do log.</param>
/// <returns>Sequencia ANSI da cor.</returns>
const char* Logger::nivel_cor( NivelLog nivel ) const
{
	switch( nivel )
	{
		case Logger::NivelLog::TIMER:
		return "\033[1;36m";
		case Logger::NivelLog::ERRO:
		return "\033[1;31m";
		case Logger::NivelLog::WARN:
		return "\033[1;34m";
		case Logger::NivelLog::INFO:
		return "\033[1;32m";
		case Logger::NivelLog::DEBUG:
		return "\033[1;33m";
		default:
		return " - ";
	}
}

bool Logger::ShouldLog( NivelLog nivel ) const
{
	const int debug = _debug.load( std::memory_order_relaxed );
	return ( debug > static_cast<int>( Logger::NivelLog::SEMLOG ) ) &&
		( static_cast<int>( nivel ) <= debug || _forca_mensagem.load( std::memory_order_relaxed ) == true );
}

/// <summary>
/// Define se o logger usara cor ANSI.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetUsarCor( bool valor )
{
	_usar_cor.store( valor,std::memory_order_relaxed );
}

/// <summary>
/// Retorna se o logger usa cor ANSI.
/// </summary>
/// <returns>True quando usa cor.</returns>
bool Logger::GetUsarCor() const
{
	return _usar_cor.load( std::memory_order_relaxed );
}

/// <summary>
/// Define se a gravacao forcada esta habilitada.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetForcaGravacao( bool valor )
{
	_forca_gravacao.store( valor,std::memory_order_relaxed );
}

/// <summary>
/// Retorna se a gravacao forcada esta habilitada.
/// </summary>
/// <returns>True quando habilitada.</returns>
bool Logger::GetForcaGravacao() const
{
	return _forca_gravacao.load( std::memory_order_relaxed );
}

/// <summary>
/// Define se o log temporario ja foi gravado.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetLogGravado( bool valor )
{
	_log_gravado.store( valor,std::memory_order_relaxed );
}

/// <summary>
/// Retorna o estado do log temporario.
/// </summary>
/// <returns>True quando ja gravado.</returns>
bool Logger::GetLogGravado() const
{
	return _log_gravado.load( std::memory_order_relaxed );
}

/// <summary>
/// Define o modo foreground.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetForeground( bool valor )
{
	_foreground.store( valor,std::memory_order_relaxed );
}

/// <summary>
/// Retorna o modo foreground.
/// </summary>
/// <returns>True quando em foreground.</returns>
bool Logger::GetForeground() const
{
	return _foreground.load( std::memory_order_relaxed );
}

/// <summary>
/// Define o uso de mensagem forcada.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetForcaMensagem( bool valor )
{
	_forca_mensagem.store( valor,std::memory_order_relaxed );
}

/// <summary>
/// Retorna o estado de mensagem forcada.
/// </summary>
/// <returns>True quando habilitada.</returns>
bool Logger::GetForcaMensagem() const
{
	return _forca_mensagem.load( std::memory_order_relaxed );
}

/// <summary>
/// Define a ultima mensagem formatada.
/// </summary>
/// <param name="valor">Nova mensagem.</param>
void Logger::SetMensagem( const std::string& valor )
{
	std::lock_guard<std::mutex> lock( _logger_mutex );
	_mensagem = valor;
}

/// <summary>
/// Retorna a ultima mensagem formatada.
/// </summary>
/// <returns>Referencia da mensagem.</returns>
std::string Logger::GetMensagem() const
{
	std::lock_guard<std::mutex> lock( _logger_mutex );
	return _mensagem;
}

/// <summary>
/// Define o arquivo principal do logger.
/// </summary>
/// <param name="valor">Nome do arquivo.</param>
void Logger::SetFilename( const std::string& valor )
{
	std::lock_guard<std::mutex> lock( _logger_mutex );
	if( _filename != valor )
	{
		CloseLogFile();
	}

	_filename = valor;
}

/// <summary>
/// Retorna o arquivo principal do logger.
/// </summary>
/// <returns>Referencia do nome do arquivo.</returns>
std::string Logger::GetFilename() const
{
	std::lock_guard<std::mutex> lock( _logger_mutex );
	return _filename;
}

/// <summary>
/// Define o tempo de gravacao temporaria em minutos.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetTempoLog( int valor )
{
	_tempo_log.store( validar_positivo( valor ),std::memory_order_relaxed );
}

/// <summary>
/// Retorna o tempo de gravacao temporaria.
/// </summary>
/// <returns>Tempo configurado em minutos.</returns>
int Logger::GetTempoLog() const
{
	return _tempo_log.load( std::memory_order_relaxed );
}

/// <summary>
/// Define a data usada para troca de arquivo de log.
/// </summary>
/// <param name="valor">Nova data.</param>
void Logger::SetDataTrocaLog( const std::string& valor )
{
	std::lock_guard<std::mutex> lock( _logger_mutex );
	_datatrocaLog = valor;
}

/// <summary>
/// Retorna a data usada para troca do log.
/// </summary>
/// <returns>Referencia da data.</returns>
std::string Logger::GetDataTrocaLog() const
{
	std::lock_guard<std::mutex> lock( _logger_mutex );
	return _datatrocaLog;
}

/// <summary>
/// Define o formato da mensagem de log.
/// </summary>
/// <param name="valor">Novo formato.</param>
void Logger::SetTamanhoMensagem( TamanhoMensagem valor )
{
	_tamanho_mensagem.store( validar_enum_int( static_cast<int>( valor ),
											   static_cast<int>( Logger::TamanhoMensagem::Curta ),
											   static_cast<int>( Logger::TamanhoMensagem::Longa ),
											   "-tm" ),std::memory_order_relaxed );
}

/// <summary>
/// Retorna o formato atual da mensagem.
/// </summary>
/// <returns>Formato atual.</returns>
Logger::TamanhoMensagem Logger::GetTamanhoMensagem() const
{
	return static_cast<Logger::TamanhoMensagem>( _tamanho_mensagem.load( std::memory_order_relaxed ) );
}

/// <summary>
/// Define o nivel atual de log.
/// </summary>
/// <param name="valor">Novo nivel.</param>
void Logger::SetDebug( NivelLog valor )
{
	_debug.store( validar_enum_int( static_cast<int>( valor ),
									static_cast<int>( Logger::NivelLog::SEMLOG ),
									static_cast<int>( Logger::NivelLog::DEBUG ),
									"-l" ),std::memory_order_relaxed );
}

/// <summary>
/// Retorna o nivel atual de log.
/// </summary>
/// <returns>Nivel atual.</returns>
Logger::NivelLog Logger::GetDebug() const
{
	return static_cast<Logger::NivelLog>( _debug.load( std::memory_order_relaxed ) );
}

/// <summary>
/// Define o novo nivel de log para restauracao futura.
/// </summary>
/// <param name="valor">Novo nivel.</param>
void Logger::SetDebugNovo( NivelLog valor )
{
	_debug_novo.store( validar_enum_int( static_cast<int>( valor ),
										 static_cast<int>( Logger::NivelLog::SEMLOG ),
										 static_cast<int>( Logger::NivelLog::DEBUG ),
										 "-l" ),std::memory_order_relaxed );
}

/// <summary>
/// Retorna o nivel futuro de log.
/// </summary>
/// <returns>Nivel futuro.</returns>
Logger::NivelLog Logger::GetDebugNovo() const
{
	return static_cast<Logger::NivelLog>( _debug_novo.load( std::memory_order_relaxed ) );
}

/// <summary>
/// Define o destino do log.
/// </summary>
/// <param name="valor">Novo destino.</param>
void Logger::SetConsoleArquivoLog( ConsoleArquivoLog valor )
{
	_console_arquivo_LOG.store( validar_enum_int( static_cast<int>( valor ),
												  static_cast<int>( Logger::ConsoleArquivoLog::SemLog ),
												  static_cast<int>( Logger::ConsoleArquivoLog::ConsoleLog ),
												  "-ca" ),std::memory_order_relaxed );
}

/// <summary>
/// Retorna o destino atual do log.
/// </summary>
/// <returns>Destino atual.</returns>
Logger::ConsoleArquivoLog Logger::GetConsoleArquivoLog() const
{
	return static_cast<Logger::ConsoleArquivoLog>( _console_arquivo_LOG.load( std::memory_order_relaxed ) );
}

/// <summary>
/// Limpa os timers internos do logger.
/// </summary>
void Logger::ResetTimers()
{
	std::lock_guard<std::mutex> lock( _logger_mutex );
	_inicio.clear();
}

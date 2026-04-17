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
 *  praticamente total compatibilidade. Devido a diferenças entre implementações da STL,
 *  foi necessário utilizar um único bloco condicional (#ifdef) para garantir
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

		std::string buffer( static_cast<std::size_t>( tamanho ),'\0' );
		std::vsnprintf( &buffer[0],static_cast<std::size_t>( tamanho ) + 1,fmt,args );

		return buffer;
	}
}

/// <summary>
/// Construtor basico.
/// </summary>
Logger::Logger():
	_usar_cor( true ),
	_forca_gravacao( false ),
	_log_gravado( false ),
	_foreground( false ),
	_forca_mensagem( false ),
	_semlf( false ),
	_timerfim( false ),
	_completa( true ),
	_mensagem(),
	_filename(),
	_tempo_log( 1 ),
	_datatrocaLog(),
	_tamanho_mensagem( TamanhoMensagem::Curta,"-tm" ),
	_debug( NivelLog::SEMLOG,"-l" ),
	_debug_novo( NivelLog::SEMLOG,"-l" ),
	_console_arquivo_LOG( ConsoleArquivoLog::SemLog,"-ca" ),
	_inicio(),
	_logger_mutex(),
	_locale_once(),
	_gravacao_once()
{
}

/// <summary>
/// Destrutor basico.
/// </summary>
Logger::~Logger()
{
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
		if( _debug == Logger::NivelLog::SEMLOG && _forca_gravacao == false && _log_gravado == false )
		{
			_console_arquivo_LOG = ConsoleArquivoLog::Log;
			_debug = NivelLog::INFO;
			_forca_gravacao = true;
		}

		log_message( Logger::NivelLog::ERRO,filename,function,line,"%s",e.what() );
	} catch( const std::exception& e )
	{
		if( _debug == Logger::NivelLog::SEMLOG && _forca_gravacao == false && _log_gravado == false )
		{
			_console_arquivo_LOG = ConsoleArquivoLog::Log;
			_debug = NivelLog::INFO;
			_forca_gravacao = true;
		}

		log_message( Logger::NivelLog::ERRO,filename,function,line,"%s",e.what() );
	} catch( ... )
	{
		if( _debug == Logger::NivelLog::SEMLOG && _forca_gravacao == false && _log_gravado == false )
		{
			_console_arquivo_LOG = ConsoleArquivoLog::Log;
			_debug = NivelLog::INFO;
			_forca_gravacao = true;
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
	std::this_thread::sleep_for( std::chrono::minutes( static_cast<int>( _tempo_log ) ) );
	LOG( Logger::NivelLog::INFO,"--------------------------------------------------------- Termino da Gravacao ---------------------------------------------------------" );
	_debug = _debug_novo;
	_log_gravado = true;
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
			_semlf = true;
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
			_timerfim = true;
			final_fmt = va_arg( args,const char* );
		}
	}
	else
	{
		_semlf = false;
	}

	log_message_base( nivel,fonte,funcao,numlinha,filename_override,final_fmt,args );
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
void Logger::log_message_base( NivelLog nivel,const char* fonte,const char* funcao,int numlinha,const char* filename_override,const char* fmt,va_list args )
{
	std::lock_guard<std::mutex> lock( _logger_mutex );

	if( nivel > _debug && _forca_mensagem == false )
	{
		return;
	}

	std::string tempo = GetDateTime( FormatoDataHora::DataHora );
	const char* fonte_ok = ( fonte != nullptr ? fonte : "" );
	const char* funcao_ok = ( funcao != nullptr ? funcao : "" );

	_mensagem.clear();

	if( _timerfim == false )
	{
		_mensagem = format_variadic_message( fmt,args );
	}
	else
	{
		std::string numero_str = format_variadic_message( fmt,args );
		int numero = 0;

		if( !numero_str.empty() )
		{
			numero = std::atoi( numero_str.c_str() );
		}

		std::ostringstream oss{};

		if( numero >= 0 && static_cast<std::size_t>( numero ) < _inicio.size() )
		{
			std::chrono::steady_clock::time_point fim = std::chrono::steady_clock::now();
			std::chrono::microseconds delta = std::chrono::duration_cast<std::chrono::microseconds>( fim - _inicio[static_cast<std::size_t>( numero )] );

			long long total_micro = delta.count();
			long long segundos = total_micro / 1000000LL;
			long long microssegundos = total_micro % 1000000LL;

			oss << "Tempo Gasto: [" << numero << "] " << segundos << ',' << std::setw( 6 ) << std::setfill( '0' ) << microssegundos << "s";
		}
		else
		{
			oss << "Tempo Gasto: [" << numero << "] ( NAO EXISTE UM VALOR INICIAL PARA ESTE TIMER. )";
		}

		_mensagem = oss.str();
		_timerfim = false;
	}

	std::string msg_tmp = _mensagem;
	msg_tmp.erase( std::remove_if( msg_tmp.begin(),msg_tmp.end(),[]( char c )
	{
		return c == '\r' || c == '\n';
	} ),msg_tmp.end() );

	const char* nivelStr = nivel_string( nivel );
	const char* cor = _usar_cor ? nivel_cor( nivel ) : "";
	const char* corTM1 = "\033[1;35m";
	const char* reset = _usar_cor ? "\033[0m" : "";

	std::string message_final{};
	if( _completa == true )
	{
		message_final = tempo + " - " + cor + "[" + nivelStr + "] " + reset + msg_tmp +
			( ( _tamanho_mensagem == Logger::TamanhoMensagem::Longa ) ?
			  std::string( corTM1 ) + " ( " + std::string( fonte_ok ) + "; " + std::string( funcao_ok ) + "; " + std::to_string( numlinha ) + " )"
			  : "" ) + reset + ( _semlf == false ? "\n" : "" );

		if( _semlf == true )
		{
			_completa = false;
		}
	}
	else
	{
		message_final = msg_tmp + ( _semlf == false ? "\n" : "" );

		if( _semlf == false )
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

	switch( _console_arquivo_LOG )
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

				std::ofstream logfile( arquivo_final,std::ios::app );
				if( !logfile.is_open() )
				{
					std::fprintf( stdout,"%s - Nao foi possivel abrir o arquivo: %s\n",tempo.c_str(),arquivo_final.c_str() );
					std::fflush( stdout );
					return;
				}

				if( _tempo_log > 0 && _forca_gravacao == true && _log_gravado == false )
				{
					_forca_gravacao = false;

					message_final = tempo + " - " + cor + "[" + nivelStr + "] " + reset +
						" ----------------------------------------------------------Inicio da Gravacao----------------------------------------------------------" +
						( ( _tamanho_mensagem == Logger::TamanhoMensagem::Longa ) ?
						  std::string( corTM1 ) + " ( " + std::string( fonte_ok ) + "; " + std::string( funcao_ok ) + "; " + std::to_string( numlinha ) + " )"
						  : "" ) + reset + "\n";

					logfile << message_final;
					logfile.flush();

					std::thread threadgrava( [this]()
					{
						this->contatempo();
					} );
					threadgrava.detach();
				}
				else
				{
					logfile << message_final;
					logfile.flush();
				}
			}

			if( _console_arquivo_LOG == Logger::ConsoleArquivoLog::Log )
			{
				break;
			}
		}
		[[fallthrough]];
		case Logger::ConsoleArquivoLog::Console:
		{
			std::fprintf( stdout,"%s",message_final.c_str() );
			std::fflush( stdout );
		}
		break;

		default:
		break;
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

/// <summary>
/// Define se o logger usara cor ANSI.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetUsarCor( bool valor )
{
	_usar_cor = valor;
}

/// <summary>
/// Retorna se o logger usa cor ANSI.
/// </summary>
/// <returns>True quando usa cor.</returns>
bool Logger::GetUsarCor() const
{
	return _usar_cor;
}

/// <summary>
/// Define se a gravacao forcada esta habilitada.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetForcaGravacao( bool valor )
{
	_forca_gravacao = valor;
}

/// <summary>
/// Retorna se a gravacao forcada esta habilitada.
/// </summary>
/// <returns>True quando habilitada.</returns>
bool Logger::GetForcaGravacao() const
{
	return _forca_gravacao;
}

/// <summary>
/// Define se o log temporario ja foi gravado.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetLogGravado( bool valor )
{
	_log_gravado = valor;
}

/// <summary>
/// Retorna o estado do log temporario.
/// </summary>
/// <returns>True quando ja gravado.</returns>
bool Logger::GetLogGravado() const
{
	return _log_gravado;
}

/// <summary>
/// Define o modo foreground.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetForeground( bool valor )
{
	_foreground = valor;
}

/// <summary>
/// Retorna o modo foreground.
/// </summary>
/// <returns>True quando em foreground.</returns>
bool Logger::GetForeground() const
{
	return _foreground;
}

/// <summary>
/// Define o uso de mensagem forcada.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetForcaMensagem( bool valor )
{
	_forca_mensagem = valor;
}

/// <summary>
/// Retorna o estado de mensagem forcada.
/// </summary>
/// <returns>True quando habilitada.</returns>
bool Logger::GetForcaMensagem() const
{
	return _forca_mensagem;
}

/// <summary>
/// Define a ultima mensagem formatada.
/// </summary>
/// <param name="valor">Nova mensagem.</param>
void Logger::SetMensagem( const std::string& valor )
{
	_mensagem = valor;
}

/// <summary>
/// Retorna a ultima mensagem formatada.
/// </summary>
/// <returns>Referencia da mensagem.</returns>
const std::string& Logger::GetMensagem() const
{
	return _mensagem;
}

/// <summary>
/// Define o arquivo principal do logger.
/// </summary>
/// <param name="valor">Nome do arquivo.</param>
void Logger::SetFilename( const std::string& valor )
{
	_filename = valor;
}

/// <summary>
/// Retorna o arquivo principal do logger.
/// </summary>
/// <returns>Referencia do nome do arquivo.</returns>
const std::string& Logger::GetFilename() const
{
	return _filename;
}

/// <summary>
/// Define o tempo de gravacao temporaria em minutos.
/// </summary>
/// <param name="valor">Novo valor.</param>
void Logger::SetTempoLog( int valor )
{
	_tempo_log = valor;
}

/// <summary>
/// Retorna o tempo de gravacao temporaria.
/// </summary>
/// <returns>Tempo configurado em minutos.</returns>
int Logger::GetTempoLog() const
{
	return _tempo_log.value;
}

/// <summary>
/// Define a data usada para troca de arquivo de log.
/// </summary>
/// <param name="valor">Nova data.</param>
void Logger::SetDataTrocaLog( const std::string& valor )
{
	_datatrocaLog = valor;
}

/// <summary>
/// Retorna a data usada para troca do log.
/// </summary>
/// <returns>Referencia da data.</returns>
const std::string& Logger::GetDataTrocaLog() const
{
	return _datatrocaLog;
}

/// <summary>
/// Define o formato da mensagem de log.
/// </summary>
/// <param name="valor">Novo formato.</param>
void Logger::SetTamanhoMensagem( TamanhoMensagem valor )
{
	_tamanho_mensagem = static_cast<int>( valor );
}

/// <summary>
/// Retorna o formato atual da mensagem.
/// </summary>
/// <returns>Formato atual.</returns>
Logger::TamanhoMensagem Logger::GetTamanhoMensagem() const
{
	return _tamanho_mensagem.value;
}

/// <summary>
/// Define o nivel atual de log.
/// </summary>
/// <param name="valor">Novo nivel.</param>
void Logger::SetDebug( NivelLog valor )
{
	_debug = static_cast<int>( valor );
}

/// <summary>
/// Retorna o nivel atual de log.
/// </summary>
/// <returns>Nivel atual.</returns>
Logger::NivelLog Logger::GetDebug() const
{
	return _debug.value;
}

/// <summary>
/// Define o novo nivel de log para restauracao futura.
/// </summary>
/// <param name="valor">Novo nivel.</param>
void Logger::SetDebugNovo( NivelLog valor )
{
	_debug_novo = static_cast<int>( valor );
}

/// <summary>
/// Retorna o nivel futuro de log.
/// </summary>
/// <returns>Nivel futuro.</returns>
Logger::NivelLog Logger::GetDebugNovo() const
{
	_debug_novo.value;
	return _debug_novo.value;
}

/// <summary>
/// Define o destino do log.
/// </summary>
/// <param name="valor">Novo destino.</param>
void Logger::SetConsoleArquivoLog( ConsoleArquivoLog valor )
{
	_console_arquivo_LOG = static_cast<int>( valor );
}

/// <summary>
/// Retorna o destino atual do log.
/// </summary>
/// <returns>Destino atual.</returns>
Logger::ConsoleArquivoLog Logger::GetConsoleArquivoLog() const
{
	return _console_arquivo_LOG.value;
}

/// <summary>
/// Limpa os timers internos do logger.
/// </summary>
void Logger::ResetTimers()
{
	_inicio.clear();
}
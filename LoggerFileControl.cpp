#include "LoggerFileControl.h"

#include <fstream>
#include <sstream>

#include "Logger.h"

#include <filesystem>

/// <summary>
/// Destrutor da classe.
/// </summary>
LoggerFileControl::~LoggerFileControl()
{
}

/// <summary>
/// Construtor da classe.
/// </summary>
/// <param name="arquivo_controle">Caminho do arquivo usado para controle do logger.</param>
LoggerFileControl::LoggerFileControl( const std::string& arquivo_controle ):
	_arquivo_controle( arquivo_controle )
{
}

/// <summary>
/// Grava os parametros do logger no arquivo de controle.
/// </summary>
/// <param name="debug">Nivel de log.</param>
/// <param name="tamanho_mensagem">Tipo da mensagem.</param>
/// <param name="tempo_log">Tempo de gravacao temporaria em minutos.</param>
/// <param name="console_arquivo_log">Destino do log.</param>
/// <param name="foreground">Indica se a aplicacao esta em foreground.</param>
/// <param name="log_gravado">Indica se o log temporario ja terminou.</param>
/// <returns>True se gravou com sucesso; caso contrario, false.</returns>
bool LoggerFileControl::GravarParametros( int debug,int tamanho_mensagem,int tempo_log,int console_arquivo_log,bool foreground,bool log_gravado )
{
	std::filesystem::path arquivo_final( _arquivo_controle );
	std::filesystem::path arquivo_tmp = arquivo_final;
	arquivo_tmp += ".tmp";

	std::ofstream arquivo( arquivo_tmp,std::ios::trunc );
	if( !arquivo.is_open() )
	{
		LOG( Logger::NivelLog::ERRO,"Falha ao abrir arquivo de controle do logger: %s",_arquivo_controle.c_str() );
		return false;
	}

	arquivo << "debug=" << debug << "\n";
	arquivo << "tamanho_mensagem=" << tamanho_mensagem << "\n";
	arquivo << "tempo_log=" << tempo_log << "\n";
	arquivo << "console_arquivo_log=" << console_arquivo_log << "\n";
	arquivo << "foreground=" << ( foreground ? 1 : 0 ) << "\n";
	arquivo << "log_gravado=" << ( log_gravado ? 1 : 0 ) << "\n";
	arquivo << "mem_gravado=1\n";

	arquivo.flush();
	arquivo.close();

	try
	{
		std::filesystem::rename( arquivo_tmp,arquivo_final );
	} catch( ... )
	{
		try
		{
			std::filesystem::remove( arquivo_final );
			std::filesystem::rename( arquivo_tmp,arquivo_final );
		} catch( ... )
		{
			LOG( Logger::NivelLog::ERRO,"Falha ao substituir arquivo de controle do logger: %s",_arquivo_controle.c_str() );
			return false;
		}
	}

	return true;
}

/// <summary>
/// Le os parametros do arquivo e aplica no logger quando houver alteracao pendente.
/// </summary>
/// <returns>True se aplicou alteracoes; caso contrario, false.</returns>
bool LoggerFileControl::AplicarParametros()
{
	std::ifstream arquivo( _arquivo_controle.c_str() );
	if( !arquivo.is_open() )
	{
		return false;
	}

	std::ostringstream buffer{};
	buffer << arquivo.rdbuf();
	std::string conteudo = buffer.str();
	arquivo.close();

	int mem_gravado = 0;
	if( LerValorInt( conteudo,"mem_gravado",mem_gravado ) == false || mem_gravado == 0 )
	{
		return false;
	}

	int debug_tmp = 0;
	int tamanho_mensagem_tmp = 0;
	int tempo_log_tmp = 1;
	int console_arquivo_log_tmp = 0;
	int foreground_tmp = 0;
	int log_gravado_tmp = 0;

	(void)LerValorInt( conteudo,"debug",debug_tmp );
	(void)LerValorInt( conteudo,"tamanho_mensagem",tamanho_mensagem_tmp );
	(void)LerValorInt( conteudo,"tempo_log",tempo_log_tmp );
	(void)LerValorInt( conteudo,"console_arquivo_log",console_arquivo_log_tmp );
	(void)LerValorInt( conteudo,"foreground",foreground_tmp );
	(void)LerValorInt( conteudo,"log_gravado",log_gravado_tmp );

	LOG( Logger::NivelLog::INFO,"Trocando parametros do logger via arquivo %s",_arquivo_controle.c_str() );

	Logger& logger = Logger::Instancia();

	logger.SetDebugNovo( static_cast<Logger::NivelLog>( debug_tmp ) );
	logger.SetDebug( static_cast<Logger::NivelLog>( debug_tmp ) );
	logger.SetTamanhoMensagem( static_cast<Logger::TamanhoMensagem>( tamanho_mensagem_tmp ) );
	logger.SetTempoLog( tempo_log_tmp );
	logger.SetConsoleArquivoLog( static_cast<Logger::ConsoleArquivoLog>( console_arquivo_log_tmp ) );
	logger.SetForeground( foreground_tmp != 0 );
	logger.SetLogGravado( log_gravado_tmp != 0 );

	std::filesystem::path arquivo_final( _arquivo_controle );
	std::filesystem::path arquivo_tmp = arquivo_final;
	arquivo_tmp += ".tmp";

	std::ofstream arquivo_saida( arquivo_tmp,std::ios::trunc );
	if( !arquivo_saida.is_open() )
	{
		LOG( Logger::NivelLog::ERRO,"Falha ao regravar arquivo de controle do logger: %s",_arquivo_controle.c_str() );
		return true;
	}

	arquivo_saida << "debug=" << debug_tmp << "\n";
	arquivo_saida << "tamanho_mensagem=" << tamanho_mensagem_tmp << "\n";
	arquivo_saida << "tempo_log=" << tempo_log_tmp << "\n";
	arquivo_saida << "console_arquivo_log=" << console_arquivo_log_tmp << "\n";
	arquivo_saida << "foreground=" << foreground_tmp << "\n";
	arquivo_saida << "log_gravado=" << log_gravado_tmp << "\n";
	arquivo_saida << "mem_gravado=0\n";

	arquivo_saida.flush();
	arquivo_saida.close();

	try
	{
		std::filesystem::rename( arquivo_tmp,arquivo_final );
	} catch( ... )
	{
		try
		{
			std::filesystem::remove( arquivo_final );
			std::filesystem::rename( arquivo_tmp,arquivo_final );
		} catch( ... )
		{
			LOG( Logger::NivelLog::ERRO,"Falha ao substituir arquivo de controle do logger: %s",_arquivo_controle.c_str() );
		}
	}

	return true;
}

/// <summary>
/// Le um valor inteiro do arquivo ja carregado em memoria.
/// </summary>
/// <param name="conteudo">Conteudo completo do arquivo.</param>
/// <param name="chave">Nome da chave a ser localizada.</param>
/// <param name="valor">Recebe o valor encontrado.</param>
/// <returns>True se encontrou a chave; caso contrario, false.</returns>
bool LoggerFileControl::LerValorInt( const std::string& conteudo,const std::string& chave,int& valor ) const
{
	std::string chave_busca = chave + "=";
	std::size_t pos_ini = conteudo.find( chave_busca );
	if( pos_ini == std::string::npos )
	{
		return false;
	}

	pos_ini += chave_busca.size();

	std::size_t pos_fim = conteudo.find( '\n',pos_ini );
	std::string valor_str{};

	if( pos_fim == std::string::npos )
	{
		valor_str = conteudo.substr( pos_ini );
	}
	else
	{
		valor_str = conteudo.substr( pos_ini,pos_fim - pos_ini );
	}

	try
	{
		valor = std::stoi( valor_str );
	} catch( ... )
	{
		return false;
	}

	return true;
}

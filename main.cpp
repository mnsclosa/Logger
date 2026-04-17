#include <chrono>
#include <exception>
#include <stdexcept>
#include <thread>

#include "Logger.h"
#include "LoggerFileControl.h"

int main()
{
	Logger& logger = Logger::Instancia();

	try
	{
		logger.SetFilename( "teste_logger.log" );
		logger.SetDataTrocaLog( logger.GetDateTime( Logger::FormatoDataHora::DataHora ).substr( 0,8 ) );
		logger.SetUsarCor( true );
		logger.SetForeground( true );
		logger.SetForcaMensagem( false );
		logger.SetLogGravado( false );
		logger.SetForcaGravacao( false );

		/* arquivo de controle para troca de parametros em runtime */
		LoggerFileControl logger_file_control( "logger_control.cfg" );

		/* configuracao inicial do logger */
		logger.SetDebug( Logger::NivelLog::DEBUG );
		logger.SetDebugNovo( Logger::NivelLog::DEBUG );
		logger.SetTamanhoMensagem( Logger::TamanhoMensagem::Curta );
		logger.SetTempoLog( 1 );
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Console );

		LOG( Logger::NivelLog::INFO,"================ INICIO DO TESTE DO LOGGER ================" );

		/* teste dos niveis basicos */
		LOG( Logger::NivelLog::ERRO,"Teste de log ERRO" );
		LOG( Logger::NivelLog::WARN,"Teste de log WARN" );
		LOG( Logger::NivelLog::INFO,"Teste de log INFO" );
		LOG( Logger::NivelLog::DEBUG,"Teste de log DEBUG" );

		/* teste de mensagem longa */
		logger.SetTamanhoMensagem( Logger::TamanhoMensagem::Longa );
		LOG( Logger::NivelLog::INFO,"Teste de mensagem longa com fonte, funcao e linha" );

		/* retorno para mensagem curta */
		logger.SetTamanhoMensagem( Logger::TamanhoMensagem::Curta );
		LOG( Logger::NivelLog::INFO,"Teste de mensagem curta" );

		/* teste somente console */
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Console );
		LOG( Logger::NivelLog::INFO,"Teste de destino Console" );

		/* teste somente arquivo */
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Log );
		LOG( Logger::NivelLog::INFO,"Teste de destino Arquivo" );

		/* teste console + arquivo */
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::ConsoleLog );
		LOG( Logger::NivelLog::INFO,"Teste de destino ConsoleLog" );

		/* teste de mensagem sem LF */
		LOG( Logger::NivelLog::INFO,"#SEMLF#","Parte 1 sem quebra -> " );
		LOG( Logger::NivelLog::INFO,"Parte 2 com quebra normal" );

		/* teste de timer */
		LOG( Logger::NivelLog::TIMER,"#TIMERINICIO#","0" );
		std::this_thread::sleep_for( std::chrono::milliseconds( 1250 ) );
		LOG( Logger::NivelLog::TIMER,"#TIMERFIM#","0" );

		/* teste de excecao com LOG_CATCH somente com log desabilitado */
		logger.SetDebugNovo( Logger::NivelLog::DEBUG );
		logger.SetDebug( Logger::NivelLog::SEMLOG );
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::SemLog );
		logger.SetForcaGravacao( false );
		logger.SetLogGravado( false );

		try
		{
			throw std::runtime_error( "Teste de excecao capturada por LOG_CATCH" );
		} catch( ... )
		{
			LOG_CATCH( "Falha generica no bloco de teste" );
		}

		/* restaura o logger para continuar os testes normais */
		logger.SetDebug( Logger::NivelLog::DEBUG );
		logger.SetDebugNovo( Logger::NivelLog::DEBUG );
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::ConsoleLog );

		/* teste de troca de parametros via arquivo */
		(void)logger_file_control.GravarParametros( static_cast<int>( Logger::NivelLog::DEBUG ),static_cast<int>( Logger::TamanhoMensagem::Longa ),
													1,static_cast<int>( Logger::ConsoleArquivoLog::ConsoleLog ),true,false );

		std::this_thread::sleep_for( std::chrono::milliseconds( 3000 ) );

		if( logger_file_control.AplicarParametros() == true )
		{
			LOG( Logger::NivelLog::INFO,"Parametros do logger aplicados via arquivo de controle" );
		}
		else
		{
			LOG( Logger::NivelLog::WARN,"Nao houve troca de parametros via arquivo de controle" );
		}

		/* testa novamente apos troca de parametros */
		LOG( Logger::NivelLog::DEBUG,"Teste DEBUG apos aplicar arquivo de controle" );
		LOG( Logger::NivelLog::INFO,"Teste INFO apos aplicar arquivo de controle" );

		/* aguarda um pouco para permitir observar a thread de gravacao temporaria do catch */
		std::this_thread::sleep_for( std::chrono::seconds( 2 ) );

		LOG( Logger::NivelLog::INFO,"================ FIM DO TESTE DO LOGGER ================" );
		logger.AguardarTerminoGravacao();
	} catch( const std::exception& e )
	{
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Console );
		logger.SetDebug( Logger::NivelLog::DEBUG );
		LOG( Logger::NivelLog::ERRO,"Erro fatal no main: %s",e.what() );
		logger.AguardarTerminoGravacao();
		return 1;
	} catch( ... )
	{
		logger.SetConsoleArquivoLog( Logger::ConsoleArquivoLog::Console );
		logger.SetDebug( Logger::NivelLog::DEBUG );
		LOG( Logger::NivelLog::ERRO,"Erro fatal desconhecido no main" );
		logger.AguardarTerminoGravacao();
		return 1;
	}

	return 0;
}

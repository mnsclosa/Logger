#pragma once

#include <string>

class LoggerFileControl
{
	public:
	LoggerFileControl( const std::string& arquivo_controle = "logger_control.cfg" );
	~LoggerFileControl();

	bool GravarParametros( int debug,int tamanho_mensagem,int tempo_log,int console_arquivo_log,bool foreground,bool log_gravado );
	bool AplicarParametros();

	private:
	bool LerValorInt( const std::string& conteudo,const std::string& chave,int& valor ) const;

	std::string _arquivo_controle;
};
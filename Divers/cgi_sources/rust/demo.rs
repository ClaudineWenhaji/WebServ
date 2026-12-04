use std::{env, io::{self, Read, Write}};
fn var(k: &str) -> String { env::var(k).unwrap_or_default() }
fn main() -> io::Result<()> {
    let mut body = Vec::new();
    io::stdin().read_to_end(&mut body)?;
    let mut out = io::stdout().lock();
    if var("QUERY_STRING") == "status=201" { write!(out, "Status: 201 Created\r\n")?; }
    write!(out, "Content-Type: text/plain; charset=utf-8\r\n\r\nLANG=Rust\nREQUEST_METHOD={}\nQUERY_STRING={}\nCONTENT_LENGTH={}\nPID={}\nBODY=", var("REQUEST_METHOD"), var("QUERY_STRING"), var("CONTENT_LENGTH"), std::process::id())?;
    out.write_all(&body)?;
    writeln!(out)?;
    Ok(())
}

fn main() {
    print!("Content-Type: text/plain; charset=utf-8\r\n");
    print!("\r\n");

    println!("Rust CGI OK");
    println!("Bonjour depuis Webserv !");
    println!("PID: {}", std::process::id());
}

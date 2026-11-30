#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <climits>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/loop.hpp>
#include <ftxui/screen/screen.hpp>
#include <functional>
#include <any>
#include <thread>
#include <format>

#include "utils.cpp"
#include "tetris_piece.cpp"

#include <ftxui/dom/canvas.hpp>
#include <ftxui/screen/color.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/app.hpp>
#include <ftxui/component/event.hpp>
#include <utility>
#include <vector>

template<std::size_t dim_w, std::size_t dim_h, std::size_t col_count>
class Engine{

	private:

		std::array<bool, dim_w * dim_h> board;
		std::size_t cell_size;

		Piece current;
		Piece held;
		Piece next;

		std::vector<Vector2D> put_ins;

		int current_piece_lowest;
		int current_piece_right_most;
		int current_piece_left_most;

		Vector2D displacement;

		Piece get_displaced_piece(){
			Piece res = this->current;

			return res;
		}

		void constexpr swap_held(){

			if( this->held.pieces.empty() ){
				this->held = this->current;
				this->current = get_random_piece();
			}
			Piece temp = this->current;
			this->current = this->held;
			this->held = temp;
		}

		void constexpr swap_next(){//next is always defined
			Piece temp = this->current;
			this->current = this->next;
			this->next = get_random_piece();
			this->displacement = {0, 0};
			this->set_mosts();
		}

		void rotate_current_counter_clockwise(){

			this->current.rotate_ccw();

			int og_lm = this->current_piece_left_most;
			int og_lowest = this->current_piece_lowest;

			this->set_mosts();

			int difx = this->current_piece_left_most != og_lm ? og_lm - this->current_piece_left_most
				: 0;

			int dify = this->current_piece_lowest != og_lowest ? og_lowest - this->current_piece_lowest
				: 0;

			Vector2D dif_vec = { difx, dify };

			for(Vector2D& block : this->current.pieces){ block = block + dif_vec; }

			this->set_mosts();

		}

		void rotate_current_clockwise(){

			this->current.rotate_cw();

			int og_lm = this->current_piece_left_most;
			int og_lowest = this->current_piece_lowest;

			this->set_mosts();

			int difx = this->current_piece_left_most != og_lm ? og_lm - this->current_piece_left_most
				: 0;

			int dify = this->current_piece_lowest != og_lowest ? og_lowest - this->current_piece_lowest
				: 0;

			Vector2D dif_vec = { difx, dify };

			for(Vector2D& block : this->current.pieces){ block = block + dif_vec; }

			this->set_mosts();

		}

		void move_current_to_right(int board_right_limit){

			if((this->current_piece_right_most) < board_right_limit ){
				this->displacement = this->displacement + Vector2D{1,0};
				++this->current_piece_left_most;
				++this->current_piece_right_most;
			}
		}

		void move_current_to_left(){

			if(this->current_piece_left_most != 0){
				this->displacement = this->displacement - Vector2D{1,0};
				--this->current_piece_left_most;
				--this->current_piece_right_most;
			}

		}

		void move_current_down(){

			this->displacement = this->displacement + Vector2D{0,1};
			++this->current_piece_lowest;

			if( this->current_piece_lowest >= dim_h / 4 + 4 ){
				for(Vector2D block : this->current.pieces){
					this->put_ins.push_back(block);
				}
				this->swap_next();
			}

		}

		ftxui::Component get_component_for_piece(const Piece& p, std::pair<int, int> d){

			return ftxui::Renderer([&p, this, d](){

					auto drawer = [&](ftxui::Canvas& c){
					for(Vector2D block : p.pieces){
					//craetes pieces that are seperated too much. will fix later
					Vector2D block_2b_drawn = block + this->displacement;
					c.DrawBlock(block_2b_drawn.first * cell_size, block_2b_drawn.second * cell_size, true, ftxui::Color::Red);
					}
					};

					auto res = ftxui::canvas(  d.first * 2, d.second * 4, drawer )
					| ftxui::size(ftxui::WIDTH, ftxui::EQUAL, d.first)
					| ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, d.second)
					| ftxui::border;

					return ftxui::vbox(ftxui::hbox(res));

					});

		}

		void set_mosts(){//for setting the left most, right most etc coordinates

			this->current_piece_left_most = INT_MAX;
			this->current_piece_right_most = INT_MIN;
			this->current_piece_lowest = INT_MIN;

			int dx = this->displacement.first;
			int dy = this->displacement.second;

			for(Vector2D block : this->current.pieces){

				this->current_piece_left_most = std::min( block.first + dx,this->current_piece_left_most );
				this->current_piece_right_most = std::max( block.first + dx,this->current_piece_right_most );
				this->current_piece_lowest = std::max( block.second + dy, this->current_piece_lowest );

			}

		}

	public:

		Engine() {

			this->board.fill(false);
			this->cell_size = dim_w / col_count;
			this->held = Piece();

			this->next = get_random_piece();
			this->current = get_random_piece();

			put_ins = {};
			this->displacement = {0, 0};

			this->set_mosts();

		}

		void start(){

			std::atomic<bool> running = true;
			ftxui::ScreenInteractive screen = ftxui::ScreenInteractive::FixedSize(dim_w, dim_h);
			int c = 0;
			int frame_rate = 500;

			/*
			ftxui::Component gameplay =
				this->get_component_for_piece(this->current, { dim_w / 3, dim_h });
				*/

			ftxui::Component gameplay =
				ftxui::Renderer([this](){

					auto drawer = [&](ftxui::Canvas& c){
					for(Vector2D block : this->current.pieces){
					//craetes pieces that are seperated too much. will fix later
					Vector2D block_2b_drawn = block + this->displacement;
					c.DrawBlock(block_2b_drawn.first * cell_size, block_2b_drawn.second * cell_size, true, ftxui::Color::Red);
					}
					};

					auto res = ftxui::canvas(  dim_w * 2, dim_h, drawer )
					| ftxui::size(ftxui::WIDTH, ftxui::EQUAL, dim_w)
					| ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, dim_h)
					| ftxui::border;

					return ftxui::vbox(ftxui::hbox(res));

					});

			ftxui::Component held_piece =
				this->get_component_for_piece(this->held, { dim_w / 3, dim_h });

			ftxui::Component test_component = ftxui::Renderer([this](){

					return ftxui::text(std::format("bottom {} height {}",
								this->current_piece_lowest,
								dim_h
								))
					| ftxui::border

					| ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 50)
					| ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 10)
					| ftxui::border;

					});

			ftxui::Components all_components = {
				test_component,
				held_piece,
				gameplay,
			};

			ftxui::Component root = ftxui::Container::Horizontal(all_components)
				| ftxui::CatchEvent([this](ftxui::Event e){

						if( e == ftxui::Event::Custom ){
						this->displacement = this->displacement + Vector2D{ 0,1 };
						this->move_current_down();
						return true;
						}
						else{

						if( e == ftxui::Event::ArrowUp ){ this->rotate_current_clockwise(); return true; }
						else if( e == ftxui::Event::ArrowDown ){ this->rotate_current_counter_clockwise(); return true; }
						else if( e == ftxui::Event::ArrowLeft ){ this->move_current_to_left(); return true; }
						else if( e == ftxui::Event::ArrowRight ){ this->move_current_to_right((dim_w/3*2) / cell_size); return true; }

						}

						return false;

						});

			std::thread ticker([&screen, &running, &frame_rate](){
					while(running){

					std::this_thread::sleep_for(std::chrono::milliseconds(frame_rate));

					screen.PostEvent(ftxui::Event::Custom);

					}
					});

			screen.Loop(root);

			running = false;
			if(ticker.joinable()){ticker.join();}

		}

};

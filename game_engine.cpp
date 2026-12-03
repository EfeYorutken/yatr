/*
	 destroy all filled causes segfault. why???
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <climits>
#include <cstddef>
#include <format>
#include <ftxui/component/component_base.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/loop.hpp>
#include <ftxui/screen/screen.hpp>
#include <thread>
#include <unordered_map>
#include <print>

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
#include <set>

template<std::size_t dim_w, std::size_t dim_h, std::size_t col_count>
class Engine{

	private:

		std::array<std::array<bool, dim_w>, dim_h> board;
		std::size_t cell_size;
		
		Piece current;
		Piece held;
		Piece next;

		std::set<Vector2D> put_ins;
		std::array<std::size_t, dim_h> row_counter;

		int current_piece_lowest;
		int current_piece_highest;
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

		void move_current_with(Vector2D dif){
			bool will_b_in_bounds_x =
				this->current_piece_left_most + dif.first >= 0 &&
				this->current_piece_right_most + dif.first < dim_w;

			bool will_b_in_bounds_y =
				this->current_piece_highest + dif.second >= 0 &&
				this->current_piece_lowest + dif.second < dim_h;

			if( will_b_in_bounds_x && will_b_in_bounds_y && !this->anything_in_direction(dif) ){

				this->current_from_board();

				this->displacement = this->displacement + dif;
				this->current_piece_left_most += dif.first;
				this->current_piece_right_most += dif.first;
				this->current_piece_lowest += dif.second;
				this->current_piece_highest += dif.second;

				this->current_to_board();

			}
		}

		void rotate_current(bool is_cw){

			this->current_from_board();

			if(is_cw){this->current.rotate_cw();}
			else{this->current.rotate_ccw();}

			this->set_mosts();

			Vector2D offshoot = {0,0};

			if( this->current_piece_left_most < 0 ){
				offshoot.first = -this->current_piece_left_most;
			}
			else if( this->current_piece_right_most >= dim_w ){
				offshoot.first = this->current_piece_right_most - dim_w - 1;
			}

			if( this->current_piece_lowest >= dim_h - 1 ){
				offshoot.second = this->current_piece_lowest - dim_h - 1;
			}

			this->displacement = this->displacement + offshoot;

			this->current_to_board();
			this->set_mosts();
		}

		void rotate_current_counter_clockwise(){ this->rotate_current(false); }

		void rotate_current_clockwise(){ this->rotate_current(true); }

		void current_from_board(){
			for(Vector2D block : this->current.pieces){

				Vector2D cords = block + this->displacement;

				int x = cords.first;
				int y = cords.second;

				this->board.at(y).at(x) = false;
			}
		}

		void current_to_board(){

			for(Vector2D block : this->current.pieces){

				Vector2D cord = block + this->displacement;

				int x = cord.first;
				int y = cord.second;

				this->board.at(y).at(x) = true;
			}

		}

		void move_current_to_right(){
			this->move_current_with( {1,0} );
		}

		void move_current_to_left(){
			this->move_current_with( {-1,0} );
		}

		void move_current_down(){
			this->move_current_with( {0,1} );
		}

		void set_mosts(){//for setting the left most, right most etc coordinates

			this->current_piece_left_most = INT_MAX;
			this->current_piece_right_most = INT_MIN;
			this->current_piece_lowest = INT_MIN;
			this->current_piece_highest = INT_MAX;

			int dx = this->displacement.first;
			int dy = this->displacement.second;

			for(Vector2D block : this->current.pieces){

				this->current_piece_left_most = std::min( block.first + dx,this->current_piece_left_most );
				this->current_piece_right_most = std::max( block.first + dx,this->current_piece_right_most );
				this->current_piece_lowest = std::max( block.second + dy, this->current_piece_lowest );
				this->current_piece_highest = std::min( block.second + dy, this->current_piece_lowest );

			}

		}

		int destroy_filled_row(){
			for(int i = dim_h - 1; i >= 0; --i){
				if(this->row_counter.at(i) == dim_w - 1){
					this->row_counter.at(i) = 0;
					return i;
				}
			}
			return -1;
		}

		void move_evertyhing_down_above(int bottom_lim){
			for(Vector2D block : this->put_ins){

				if( block.second >= bottom_lim ){
					//takes time, probably will convert put_ins to an unordered_set
					Vector2D new_block = block;
					++new_block.second;
					this->put_ins.erase(block);
				}

			}
		}

		void update_row_count(int bottom_row){
			std::unordered_map<int, int> new_counts = {};
			for(Vector2D block : this->put_ins){
				++new_counts.at(block.second);
			}
			for(int i = dim_h-1; i >= bottom_row; --i){
				if( new_counts.contains(i) ){ this->row_counter.at(i) = new_counts.at(i); }
			}
		}

		void fill_row_counter(){

			for(Vector2D block : this->current.pieces){
				++this->row_counter.at(block.second);
			}

		}

		void destroy_all_filled(){

			while(true){

				int destroyed_row = this->destroy_filled_row();
				if(destroyed_row == -1){break;}

				this->move_evertyhing_down_above(destroyed_row);
				this->update_row_count(destroyed_row);

			}

		}

		//should have thought implementing the 'mosts' as indicies/references before
		bool anything_in_direction(Vector2D dir){
			for(Vector2D block : this->current.pieces){
				Vector2D b = block + this->displacement;
				if(this->put_ins.contains( b + dir )){ return true; }
			}
			return false;
		}

		bool anything_below(){ return this->anything_in_direction( {0,1} ); }
		bool anything_to_the_right(){ return this->anything_in_direction( {1,0} ); }
		bool anything_to_the_left(){ return this->anything_in_direction( {-1,0} ); }

	public:

		Engine() {

			for(int i = 0; i < dim_h; ++i){
				for(int j = 0; j < dim_w; ++j){ this->board.at(i).at(j) = false; }
			}
			this->cell_size = dim_w / col_count;
			this->held = Piece();

			this->next = get_random_piece();
			this->current = get_random_piece();

			put_ins = {};
			this->displacement = {0, 0};
			this->row_counter.fill(0);

			this->set_mosts();

		}

		void start(){

			ftxui::ScreenInteractive screen = ftxui::ScreenInteractive::Fullscreen();
			int rate = 100;
			std::atomic<bool> running = true;
			this->current_to_board();

			ftxui::Component test_component = ftxui::Renderer([&](){

					return ftxui::text(std::format("running {} highest {}",
								this->current_piece_highest <= 0, this->current_piece_highest
								));

					});

			ftxui::Component canvas = ftxui::Renderer([this, &screen](){

					return ftxui::canvas(dim_w * cell_size, dim_h * cell_size, [this, &screen](ftxui::Canvas& c){

							if( this->current_piece_lowest == dim_h - 1 || this->anything_below()){

							for(Vector2D block : this->current.pieces){
							Vector2D put_this_in = block + this->displacement;
							this->put_ins.insert( put_this_in );
							}

							this->swap_next();

							}

							this->current_to_board();
							this->fill_row_counter();
							this->destroy_all_filled();

							if(this->current_piece_highest <= 0 && this->anything_below()){ screen.Exit(); }

							for(int i = 0; i < dim_h; ++i){
							for(int j = 0; j < dim_w; ++j){

							c.DrawBlock(j * cell_size, i * cell_size, this->board.at(i).at(j), ftxui::Color::Red);

							}
							}

							for(Vector2D put_in : this->put_ins){
							c.DrawBlock(put_in.first * cell_size, put_in.second * cell_size,
									true, ftxui::Color::Blue);
							}

							}) | ftxui::border;

					});

			std::thread ticker = std::thread([&rate, &screen, &running](){


					while(running){
					std::this_thread::sleep_for(std::chrono::milliseconds(rate));

					screen.PostEvent(ftxui::Event::Custom);
					}
					});

			ftxui::Components all_components = {
				canvas,
				test_component 
			};

			ftxui::Component root = ftxui::Container::Horizontal(all_components);

			root |= ftxui::CatchEvent([this](ftxui::Event e){

					if( e == ftxui::Event::Custom ){

					this->current_from_board();

					this->move_current_down();

					this->current_to_board();

					return true;
					}
					else{

					if(e == ftxui::Event::ArrowRight){ this->move_current_to_right(); return true; }
					else if(e == ftxui::Event::ArrowLeft){ this->move_current_to_left(); return true; }
					else if(e == ftxui::Event::ArrowUp){ this->rotate_current_clockwise(); return true; }
					else if(e == ftxui::Event::ArrowDown){ this->rotate_current_counter_clockwise(); return true; }

					}

					return false;
			});

			screen.Loop(root);

			running = false;
			if( ticker.joinable() ){ticker.join();}

		}

};
